"""Add chapter markers and an optional English controls track to the gameplay films."""
import argparse
import json
from pathlib import Path
import struct
import subprocess
import tempfile

# Frame numbers follow Showcase::advance at 30 Hz. The excerpts captured
# with TideFirst/TideLast and the separate vehicle reel have other timings.
FPS=30
FRAMES=2834
CHAPTERS=(
    (0,'Abu Dhabi'),
    (89,'Running and jumping'),
    (243,'Driving the Rimal GT'),
    (621,'Garage and island map'),
    (763,'Bridge Sprint'),
    (1803,'Morning edition'),
    (2574,'Night drive and GPS'),
)
GUIDE=(
    (0,85,'Choose Free roam and press Enter.'),
    (89,162,'Move with WASD. Hold Shift to run.'),
    (163,241,'Press Space to jump.'),
    (243,338,'Walk up to a stopped car.\nPress F or E at either door.'),
    (339,421,'Press F2 for photo mode.\nUse the mouse to orbit the driver.'),
    (422,517,'Hold W to accelerate. Steer with A and D.'),
    (518,620,'S brakes or reverses.\nSpace applies the handbrake.'),
    (621,716,'Press G to browse all 14 cars.'),
    (717,800,'M opens the map. Tab opens time trials.'),
    (806,897,'Select Bridge Sprint and press Enter.'),
    (898,1003,'Drive through the gates in order.'),
    (1085,1210,'Watch the arrows ahead.\nSlow down when they turn red.'),
    (1261,1387,'Press R to return to the last gate.\nRecovery adds two seconds.'),
    (1505,1637,'Reach the finish in 38 seconds for gold.'),
    (1724,1802,'The game saves your best time.'),
    (1803,1889,'Press J to start a courier job.'),
    (1890,1999,'Pick up the yellow parcel on foot.\nPress F to get in the car.'),
    (2000,2111,'Follow the route to Market Street.'),
    (2247,2375,'Stop in the ring. When it turns green,\npress F to get out.'),
    (2389,2518,'Run to the marker to hand over the parcel.'),
    (2519,2608,'Finish within 31 seconds for express delivery.'),
    (2632,2730,'Press M, then D for GPS destinations.\nSelect a stop and press F to pin it.'),
    (2731,2830,'Follow the arrows. Pin the same stop\nagain to end guidance.'),
)

# Starts in Tests/StreetReel.h. The reel uses the game's 30 Hz capture clock.
STREET_CHAPTERS=(
    (0,'Abdeljalil'),
    (64,'A wave on Al Maryah Boulevard'),
    (155,'Guard and counter'),
    (238,'Combo and recovery'),
    (387,'Rimal GT and Island Radio'),
    (549,'Car contact'),
    (652,'Luma E and the five skies'),
    (845,'Falak Aero at sunset'),
)
STREET_TIPS=(
    (8,62,'Choose Free roam and press Enter.'),
    (66,152,'Press B to wave to someone nearby.'),
    (156,235,'Hold the right mouse button to guard.'),
    (240,301,'Tap K twice for a combo. X kicks.'),
    (305,383,'Step away to end the encounter.'),
    (388,465,'Press F to enter. W accelerates.'),
    (467,548,'N toggles the radio. [ and ] change tracks.'),
    (550,648,'Use S to brake and R to recover.'),
    (653,745,'Press Y to change the time of day.'),
    (748,842,'Release W to slow down in an electric car.'),
    (846,910,'Press T to take off in a flying car.'),
    (914,990,'Hold Shift to climb or Ctrl to descend.'),
    (992,1065,'Press T above an open road to land.'),
)

# Tests/CompanionReel.h records a single 1,038 frame journey.
NORA_CHAPTERS=(
    (0,'Show companion'),(96,'Pin Point'),(177,'Water Garden'),
    (414,'Al Maryah Boulevard'),(505,'Getting in'),(609,'Riding together'),
    (826,'Getting out'),(952,'Turning Nora off')
)
NORA_TIPS=(
    (0,91,'Select Show companion and press Enter\nto bring Nora along.'),
    (96,175,'In Pin Point, click a stop or clear ground\nto teleport there together.'),
    (180,274,'Stand still and press B to wave.'),
    (278,409,'Move with WASD. Hold Shift to run.\nNora follows you on foot.'),
    (416,500,'Press Esc to open the pause menu.\nChoose Pin Point to travel again.'),
    (506,602,'Press F beside a stopped car.\nNora gets in with you.'),
    (620,688,'Nora rides in the passenger seat.'),
    (694,814,'Hold W to accelerate. Press S to brake.'),
    (828,945,'Stop and press F to get out.\nNora returns to your side.'),
    (953,1035,'Use Show companion to turn Nora off.\nThe game saves your choice.'),
)

ISLAND_CHAPTERS=(
    (0,'Show companion'),(72,'Pin Point'),(162,'Louvre Abu Dhabi'),
    (261,'Yas Island'),(330,'Marina footbridge'),(552,'Yas Marina Circuit'),
    (636,'One Ocean'),(732,'Fountain Avenue'),(819,'Matamir overlook'),
    (900,'Airport parking'),(1083,'Nora in the passenger seat'),(1155,'Directions to the Waterfront')
)
ISLAND_TIPS=(
    (0,70,'Choose Show companion to invite Nora.'),
    (73,159,'Open Pin Point. Use A or D to change lists.'),
    (163,259,'Choose Louvre Abu Dhabi and press Enter.\nWalk with WASD.'),
    (262,326,'Select Marina footbridge on the Yas + Airport list.'),
    (331,447,'Hold Shift to run up the steps.\nNora follows across the bridge.'),
    (553,632,'Visit Yas Marina Circuit from Pin Point.'),
    (637,728,'Select One Ocean in Parks. Press B to wave.'),
    (733,815,'Follow the indoor paths on the minimap.'),
    (820,896,'Visit Matamir overlook for a view of Yas Island.'),
    (901,969,'Choose Airport parking under Yas + Airport.'),
    (973,1080,'Press F beside a parked car.'),
    (1084,1152,'Nora joins you in the passenger seat.'),
    (1156,1227,'Open M and press F to pin a route home.'),
    (1231,1346,'Accelerate with W and steer with A and D.')
)

MARINA_CHAPTERS=(
    (0,'Missions'),(54,'Marina Circuit Tournament'),(135,'Choose Formula'),
    (309,'Starting grid'),(432,'Opening sprint'),(600,'Onboard'),
    (723,'Under the hotel'),(858,'Round results'),(945,'Reverse grid'),
    (1047,'Grand final'),(1193,'Championship'),(1296,'Back to free roam')
)
MARINA_TIPS=(
    (0,52,'Open Missions from the title or pause menu.'),
    (55,133,'Choose Formula to enter the three-round tournament.'),
    (136,206,'Use W and S to compare the three cars.'),
    (208,307,'Choose one car for all three rounds.\nPress Enter or click Join tournament.'),
    (314,426,'Hold W and wait for the lights to go out.'),
    (436,515,'Use A and D to pass. Hold Shift to deploy boost.'),
    (519,598,'Brake with S. Braking recovers boost.'),
    (603,710,'Press V to switch cameras. Hold Q to look behind.'),
    (724,850,'Race assist helps you turn and brake.\nPress F to toggle it.'),
    (859,942,'Your car and points are saved after each round.'),
    (946,1042,'The second race reverses the finishing order.'),
    (1048,1188,'The two-lap final starts in championship order.'),
    (1194,1291,'The most points win. The latest finish breaks a tie.'),
    (1297,1348,'Nora rejoins you in free roam.')
)

def timestamp(frame):
    minutes,ms=divmod(round(1000*frame/FPS),60000)
    seconds,ms=divmod(ms,1000)
    return f'00:{minutes:02d}:{seconds:02d},{ms:03d}'

def inspect(path):
    return json.loads(subprocess.check_output(['ffprobe','-v','error','-show_streams',
        '-show_chapters','-of','json',path]))

def streams(path):
    # Stream copy compares the compressed video and audio without decoding.
    return subprocess.check_output(['ffmpeg','-v','error','-i',path,'-map','0:v:0',
        '-map','0:a:0','-c','copy','-f','streamhash','-hash','sha256','-'])

def optional_track(path,track):
    # Some MP4 muxers enable the first subtitle track even with disposition 0.
    # Clear only the track_enabled bit on the newly muxed control text.
    def boxes(file,offset,limit,kind):
        while offset+8<=limit:
            file.seek(offset)
            size,name=struct.unpack('>I4s',file.read(8))
            if size==1:size=struct.unpack('>Q',file.read(8))[0]
            end=offset+size if size else limit
            if end>limit or end<file.tell():raise RuntimeError('Malformed MP4 box')
            if name==kind:yield file.tell(),end
            offset=end
    with path.open('r+b') as file:
        for movie in boxes(file,0,path.stat().st_size,b'moov'):
            for entry in boxes(file,*movie,b'trak'):
                for start,end in boxes(file,*entry,b'tkhd'):
                    version,_,_,flags=file.read(4)
                    number=start+(20 if version else 12)
                    if version>1 or number+4>end:raise RuntimeError('Invalid track header')
                    file.seek(number)
                    if struct.unpack('>I',file.read(4))[0]==track:
                        file.seek(start+3)
                        file.write(bytes([flags & ~1]))
                        return
    raise RuntimeError('Missing text track')

def annotate(source,destination,streets=False,nora=False,islands=False,marina=False):
    if marina:frames,markers,tips=1350,MARINA_CHAPTERS,MARINA_TIPS
    elif islands:frames,markers,tips=1350,ISLAND_CHAPTERS,ISLAND_TIPS
    elif nora:frames,markers,tips=1038,NORA_CHAPTERS,NORA_TIPS
    elif streets:frames,markers,tips=1071,STREET_CHAPTERS,STREET_TIPS
    else:frames,markers,tips=FRAMES,CHAPTERS,GUIDE
    source,destination=Path(source).resolve(),Path(destination).resolve()
    if destination==source or destination.exists():
        raise FileExistsError('Choose a new name for the annotated MP4.')
    original=inspect(source)
    video=next(s for s in original['streams'] if s['codec_type']=='video')
    if int(video['nb_frames'])!=frames or video['avg_frame_rate']!=f'{FPS}/1':
        raise ValueError(f'Expected a {frames:,} frame Tideline gameplay film at {FPS} fps.')
    with tempfile.TemporaryDirectory(dir=destination.parent) as tmp:
        chapters,guide,out=(Path(tmp)/name for name in ('chapters.txt','controls.srt','movie.mp4'))
        marks=';FFMETADATA1\n'
        ends=[f for f,_ in markers[1:]]+[frames]
        for (start,title),end in zip(markers,ends):
            marks+=f'[CHAPTER]\nTIMEBASE=1/{FPS}\nSTART={start}\nEND={end}\ntitle={title}\n'
        chapters.write_text(marks,encoding='utf-8')
        guide.write_text(''.join(f'{n}\n{timestamp(a)} --> {timestamp(b)}\n{text}\n\n'
                          for n,(a,b,text) in enumerate(tips,1)),encoding='utf-8')
        subprocess.run(['ffmpeg','-v','error','-i',source,'-f','ffmetadata','-i',chapters,
            '-i',guide,'-map','0:v:0','-map','0:a:0','-map','2:s:0','-map_metadata','0',
            '-map_chapters','1','-c','copy','-c:s','mov_text','-metadata:s:s:0','language=eng',
            '-metadata:s:s:0','handler_name=Keyboard controls','-disposition:s:0','0',
            '-movflags','+faststart',out],check=True)
        info=inspect(out)
        if streams(source)!=streams(out):raise RuntimeError('Media streams changed')
        if [c['tags']['title'] for c in info['chapters']]!=[t for _,t in markers]:
            raise RuntimeError('Missing chapter markers')
        captions=next(s for s in info['streams'] if s['codec_type']=='subtitle')
        if captions['disposition']['default']:
            optional_track(out,int(captions['id'],0))
            captions=next(s for s in inspect(out)['streams'] if s['codec_type']=='subtitle')
        recovered=subprocess.check_output(['ffmpeg','-v','error','-i',out,'-map','0:s:0',
                                           '-f','srt','-'],text=True)
        if captions['disposition']['default'] or any(line not in recovered for _,_,line in tips):
            raise RuntimeError('Incorrect subtitle track')
        out.rename(destination)
        print(f'{destination.name} has {len(markers)} chapters and {len(tips)} optional control tips. Video and audio hashes match.')

if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('source',type=Path)
    parser.add_argument('destination',type=Path)
    reel=parser.add_mutually_exclusive_group()
    reel.add_argument('--streets',action='store_true',help='Use timings for the 35.7-second street gameplay reel')
    reel.add_argument('--nora',action='store_true',help='Use timings for Pin Point and Show companion')
    reel.add_argument('--islands',action='store_true',help='Use timings for the island route')
    reel.add_argument('--marina',action='store_true',help='Use timings for the Formula tournament')
    opts=parser.parse_args()
    annotate(opts.source,opts.destination,opts.streets,opts.nora,opts.islands,opts.marina)
