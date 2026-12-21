"""Extend the Waterfront route planner with roads from the supplied island survey.
Run after a base Tools/world.py build and make .work/roadcheck. No network calls.
"""
from pathlib import Path
import math
import struct
import subprocess
import numpy as np
from scipy.spatial import cKDTree
from scipy.sparse import csr_matrix
from scipy.sparse.csgraph import connected_components
from districts import RAW, ROOT, OUT, read, store

def candidates():
    old=read(ROOT/'Raw/Islands/Drives.json')
    nodes=(np.asarray(old['points_cm'],dtype=np.float64)*.01).tolist()
    west=len(nodes)
    original=set()
    for _,_,chain in old['drives'].values():original.update(zip(chain,chain[1:]))
    lookup={}
    def point(x,y,z):
        key=(round(x,2),round(y,2),round(z,1))
        if key not in lookup:
            lookup[key]=len(nodes)
            nodes.append((x,y,z))
        return lookup[key]
    links={}
    ends=set()
    def connect(a,b,way):
        if a!=b:links[a,b]=way
    for file in ('Streets','MinaLinks'):
        for osm,kind,width,one,line in read(RAW/(file+'.json.gz')):
            # On this 21 m westbound carriageway the viaduct piers occupy
            # the centre lane. Stay in the right lane under the viaduct.
            if osm==85286518:
                assert one and width>20
                for v in line:
                    d=math.dist(v[:2],(20551.4,-2147.5))
                    if d<52:
                        shift=1.85*(1+math.cos(math.pi*d/52))
                        v[0]+=.13*shift
                        v[1]-=.99*shift
            a=point(*line[0]);ends.add(a)
            for p,q in zip(line,line[1:]):
                n=max(1,math.ceil(math.dist(p,q)/9))
                for j in range(1,n+1):
                    b=point(*(x+(y-x)*j/n for x,y in zip(p,q)))
                    connect(a,b,osm)
                    if not one:connect(b,a,osm)
                    a=b
            ends.add(a)
    points=np.asarray(nodes,dtype='<f8').round(3).astype('<f4')
    def addpair(a,b,reason):
        if (a,b) not in links and (b,a) not in links:
            connect(a,b,reason)
            connect(b,a,reason)
    # Simplifying road curves can leave an exit between two samples of a
    # through lane. Split the directed segment at the exit, on the same deck.
    ids=np.asarray(sorted(ends))
    raw=np.asarray(sorted(links),'<i4')
    segments=points[raw]
    nearby=cKDTree(segments.mean(1)).query_ball_point(points[ids],5.)
    for a,row in zip(ids,nearby):
        for k in row:
            b,c=raw[k]
            if b==a or c==a:continue
            u,v=segments[k]
            d=v-u
            t=(points[a]-u).dot(d)/max(.00001,d.dot(d))
            if not .02<t<.98:continue
            offset=points[a]-(u+d*t)
            if offset.dot(offset)<.25**2 and abs(offset[2])<.12:
                if (b,a) not in links:connect(b,a,-3)
                if (a,c) not in links:connect(a,c,-3)
    adjacent=cKDTree(points[west:]).query_ball_point(points[ids],.7)
    for a,row in zip(ids,adjacent):
        for b in row:
            if abs(points[a,2]-points[b+west,2])<.19:addpair(a,b+west,-1)
    # The Waterfront uses lane paths, the expansion uses road centres.
    # Join where they share the same street in the Mina overlap.
    baseTree=cKDTree(points[:west])
    dist,nearest=baseTree.query(points[west:],distance_upper_bound=4.)
    for n in np.flatnonzero(np.isfinite(dist)):
        i=nearest[n]
        if abs(points[n+west,2]-points[i,2])<.24:addpair(i,n+west,-2)
    edges=np.asarray(sorted(links),'<u4')
    ways=np.asarray([links[a,b]for a,b in edges],dtype=np.int64)
    print('Candidates',len(nodes),'points,',len(edges),'links,',sum(ways==-2),'western connections')
    with (OUT/'Links.bin').open('wb') as f:
        f.write(struct.pack('<2I',len(points),len(edges)))
        points.tofile(f);edges.tofile(f)
    np.savez(OUT/'Candidates.npz',west=west,original=np.asarray(sorted(original),'<u4'),ways=ways)
    subprocess.run([OUT/'roadcheck'],cwd=ROOT,check=True)

def checked():
    info=np.load(OUT/'Candidates.npz')
    west=int(info['west'])
    with (OUT/'Links.bin').open('rb') as f:
        n,m=struct.unpack('<II',f.read(8))
        pts=np.fromfile(f,'<f4',n*3).reshape(n,3)
        edges=np.fromfile(f,'<u4',m*2).reshape(m,2)
    status=np.fromfile(OUT/'Passable.bin','u1')
    assert len(status)==m
    print('Passable, grade, water, support, obstacle, parked',np.bincount(status))
    return west,pts,info['original'],edges[status==0],info['ways'][status==0]

def components(nodes,edges):
    graph=csr_matrix((np.ones(len(edges),'u1'),edges.T),shape=(len(nodes),len(nodes)))
    return connected_components(graph,directed=True,connection='strong')[1]

def main():
    candidates()
    west,pts,original,edges,ways=checked()
    groups=components(pts,np.concatenate((original,edges)))
    counts=np.bincount(groups)
    sample=groups[original[0,0]]
    main=np.argmax(counts)
    print('West',sample,counts[sample],'Largest',main,counts[main])
    for i in np.argsort(counts)[-10:][::-1]:
        mask=groups==i
        print(i,counts[i],pts[mask,:2].min(0).astype(int),pts[mask,:2].max(0).astype(int))
    assert sample==main,'No round trip between the Waterfront and Yas'
    for x,y,z in [(786,-3602,2.5),(22201,1006,2.5),(29381,1751,2.5)]:
        assert np.linalg.norm(pts[groups==main]-[x,y,z],axis=1).min()<100, (x,y)
    keep=groups==main
    keep[:west]=True
    mask=np.all(keep[edges],axis=1)
    result=(np.cumsum(keep)-1)[edges[mask]]
    more=pts[keep][west:]
    print(len(more),'additional GPS vertices',len(result),'connections')
    store(RAW/'DriveLinks.json.gz',dict(start=west,vertices=more.astype('f8').round(3).tolist(),edges=result.tolist()))

if __name__=='__main__':main()
