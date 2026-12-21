"""Skeleton-root cleanup from the supplied Abdeljalil FBX exporter."""
import struct

def child(elem,key):
    return next(e for e in elem.elems if e.id==key)
def collapse_rig_object(root):
    """Drop Blender's identity-only rig Null before writing.
    The root joint is the only skeleton root in both mesh and animation files.
    """
    objects=child(root,b'Objects')
    links=child(root,b'Connections')
    defs=child(root,b'Definitions')
    models=[e for e in objects.elems if e.id==b'Model']
    nulls=[e for e in models if e.props[2][4:]==b'Null']
    assert len(nulls)==1,nulls
    null=nulls[0];uid=null.props[0]
    assert null.props[1][4:].split(b'\0')[0]==b'Armature'
    zero=struct.pack('<q',0)
    assert any(c.props[1]==uid and c.props[2]==zero for c in links.elems)
    bone=next(e for e in models if e.props[1][4:].split(b'\0')[0]==b'root')
    assert any(c.props[1]==bone.props[0] and c.props[2]==uid for c in links.elems)
    remove={uid}
    # Remove animation channels on the Blender container only. Root keys stay intact.
    more=True
    while more:
        more=False
        for c in links.elems:
            if c.props[2] in remove and c.props[1] not in remove:
                obj=next((p for p in objects.elems if p.props and p.props[0]==c.props[1]),None)
                if obj and obj.id in (b'AnimationCurve',b'AnimationCurveNode',b'NodeAttribute'):
                    remove.add(c.props[1]);more=True
    links.elems[:]=[c for c in links.elems if c.props[1] not in remove and c.props[2] not in remove-{uid}]
    for c in links.elems:
        if c.props[2]==uid:
            assert c.props[0][4:]==b'OO'
            c.props[2]=zero
    for e in objects.elems:
        if e.id!=b'Pose':continue
        e.elems[:]=[el for el in e.elems if el.id!=b'PoseNode' or child(el,b'Node').props[0] not in remove]
        child(e,b'NbPoseNodes').props[0]=struct.pack('<i',sum(p.id==b'PoseNode' for p in e.elems))
    # The full skin bind pose also covers the shape geometry, omit duplicate mesh-only poses.
    poses=[p for p in objects.elems if p.id==b'Pose']
    if len(poses)>1:
        best=max(poses,key=lambda e:len(e.elems))
        remove.update(p.props[0] for p in poses if p!=best)
    import collections
    deleted=collections.Counter(e.id for e in objects.elems if e.props and e.props[0] in remove)
    objects.elems[:]=[e for e in objects.elems if not e.props or e.props[0] not in remove]
    for d in defs.elems:
        if d.id==b'Count':
            d.props[0]=struct.pack('<i',struct.unpack('<i',d.props[0])[0]-sum(deleted.values()))
        elif d.id==b'ObjectType' and d.props[0][4:] in deleted:
            count=child(d,b'Count')
            n=struct.unpack('<i',count.props[0])[0]-deleted[d.props[0][4:]]
            count.props[0]=struct.pack('<i',n)
