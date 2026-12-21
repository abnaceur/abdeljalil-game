"""Exercise either installed game with a private temporary display and profile.

All input is sent to a new Xvfb process. No desktop session or live profile is used.
Uses Ubuntu's python3-xlib, python3-pil, xvfb, xauth and Mesa software OpenGL.
"""
import argparse
from collections import namedtuple
import contextlib
import os
from pathlib import Path
import secrets
import shutil
import struct
import subprocess as sp
import tempfile
import time

from PIL import Image, ImageStat
from Xlib import X, XK, display, protocol
from Xlib.ext import xtest
from Captures import check_title

ROOT=Path(__file__).resolve().parents[1]

def wait_for(check,limit=30):
    start=time.monotonic()
    while time.monotonic()-start<limit:
        value=check()
        if value:return value
        time.sleep(.08)
    raise RuntimeError('Timed out waiting for '+str(check))

@contextlib.contextmanager
def private_display(folder):
    binary=shutil.which('Xvfb') or Path.home()/'.local/opt/tideline-tools/usr/bin/Xvfb'
    number=next(n for n in range(156,256) if not Path(f'/tmp/.X11-unix/X{n}').exists() and not Path(f'/tmp/.X{n}-lock').exists())
    cookie=folder/'auth'
    cookie.touch(mode=0o600)
    env=dict(os.environ,DISPLAY=f':{number}',XAUTHORITY=str(cookie),SDL_VIDEODRIVER='x11',SDL_AUDIODRIVER='dummy',
             XDG_STATE_HOME=str(folder/'state'),XDG_CONFIG_HOME=str(folder/'config'),HOME=str(folder),
             TD_GPU='integrated',LIBGL_ALWAYS_SOFTWARE='1',LP_NUM_THREADS='6',__GLX_VENDOR_LIBRARY_NAME='mesa')
    env.pop('__NV_PRIME_RENDER_OFFLOAD',None)
    env.pop('TIDELINE_PHOTOS',None)
    env.pop('WAYLAND_DISPLAY',None)
    env.update(SDL_VIDEO_DRIVER='x11',SDL_AUDIO_DRIVER='dummy')
    env['MESA_SHADER_CACHE_DIR']=str(ROOT/'.work/desktop-gl')
    sp.run(['xauth','-f',cookie,'add',env['DISPLAY'],'.',secrets.token_hex(16)],check=True)
    server=sp.Popen([binary,env['DISPLAY'],'-screen','0','1024x576x24','-nolisten','tcp','-auth',cookie,'-noreset','-r'])
    try:
        wait_for(lambda: Path(f'/tmp/.X11-unix/X{number}').exists(),8)
        assert server.poll() is None
        os.environ['XAUTHORITY']=str(cookie)
        connection=display.Display(env['DISPLAY'])
        try:yield connection,env
        finally:connection.close()
    finally:
        server.terminate()
        server.wait(timeout=8)

def check_session(executable,connection,env,screens,photo,unreal=False,activities=False,championship=False):
    home=Path(env['HOME'])
    save=home/'state/tideline/Tideline.tds'
    def profile():
        nonlocal save
        if unreal and not save.is_file():
            save=next(home.rglob('Tideline.tds'),save)
        if not save.is_file():return None
        raw=save.read_bytes()
        assert (len(raw),raw[:4]) in ((140,b'TDS6'),(228,b'TDS7'))
        h=2166136261
        for b in raw[:-4]:h=((h^b)*16777619)&0xffffffff
        assert struct.unpack_from('<I',raw,len(raw)-4)[0]==h
        return struct.unpack_from('<IIfi',raw,64)
    root=connection.screen().root
    env['TIDELINE_TEST_WINDOW']='1'
    State=namedtuple('State','frame page driving door speed selected pin grounded motion audio')
    def state():
        if child.poll() is not None:raise RuntimeError('Game closed before reaching a scene')
        # Read the whole label in a single X request. A chunked read across
        # two frames can splice the previous frame's suffix onto the next.
        prop=wnd.get_property(wm_name_atom,X.AnyPropertyType,0,128)
        name=prop.value.decode('utf-8',errors='replace') if prop else ''
        if ' | ' not in name:return None
        return State(*map(float,name.split(' | ')[-1].split()))
    wm_name_atom=connection.intern_atom('WM_NAME')
    def until(check,seconds=180 if unreal else 75):
        def ready():
            s=state()
            if s and check(s):return s
        try:return wait_for(ready,seconds)
        except RuntimeError as err:raise RuntimeError('Last state was '+str(state())) from err
    last_key=None
    def press(key,page,*,hold_until=None,when=lambda s:True):
        nonlocal last_key
        code=connection.keysym_to_keycode(XK.string_to_keysym(key))
        assert code and child.poll() is None
        before=until(lambda s:True)
        if last_key==key:
            # Give slow software rendering a frame to consume the release.
            # Otherwise two adjacent XTest events can look like key repeat.
            before=until(lambda s:s.frame>before.frame)
        last_key=key
        xtest.fake_input(connection,X.KeyPress,code)
        connection.sync()
        try:
            if hold_until:until(lambda s:s.frame>=before.frame+2 and hold_until(s))
            elif unreal:until(lambda s:s.frame>=before.frame+1)
            else:time.sleep(.08)
        finally:
            xtest.fake_input(connection,X.KeyRelease,code)
            connection.sync()
        return until(lambda s:s.frame>=before.frame+2 and s.page==page and when(s))
    def test_guard():
        xtest.fake_input(connection,X.ButtonPress,3)
        connection.sync()
        try:
            until(lambda s:s.motion==15)
            press('a',1,hold_until=lambda s:s.motion==8)
            stopped=until(lambda s:s.motion==15)
            until(lambda s:s.motion==15 and s.frame>=stopped.frame+5)
            shot('guard')
        finally:
            xtest.fake_input(connection,X.ButtonRelease,3)
            connection.sync()
        until(lambda s:s.motion in (0,11))
        print('Held right mouse guard through a sidestep and stop.',flush=True)
    def test_time_settings():
        def saved(light):
            raw=save.read_bytes() if save.is_file() else b''
            return len(raw) in (140,228) and struct.unpack_from('<I',raw,20)[0]==light
        wait_for(lambda:saved(4))
        for row in range(1,5):
            press('Down',5,when=lambda s:s.selected==row)
        for key,sky in [('Right',1),('Right',2),('Right',3),('Right',0),('Left',3),('Right',0),('Right',4)]:
            press(key,5)
            wait_for(lambda:saved(sky))
            profile()
        print('Time-of-day controls and autosave passed in both directions.',flush=True)
    def test_on_foot():
        def send(key,down):
            code=connection.keysym_to_keycode(XK.string_to_keysym(key))
            assert code
            xtest.fake_input(connection,X.KeyPress if down else X.KeyRelease,code)
            connection.sync()
        try:
            send('w',True)
            until(lambda s:s.motion==1 and 1<s.speed<2)
            send('Shift_L',True)
            until(lambda s:s.motion==2 and s.speed>3)
            send('space',True)
            until(lambda s:not s.grounded and s.motion in (3,4))
            shot('jump')
        finally:
            for key in ('space','Shift_L','w'):send(key,False)
        until(lambda s:s.grounded and s.speed<.2 and s.motion==0)
    def click_row(source,x,y,row,page):
        current=until(lambda s:s.page==source)
        xtest.fake_input(connection,X.MotionNotify,x=x,y=y)
        connection.sync()
        before=until(lambda s:s.frame>current.frame+1 and (row is None or s.selected==row))
        xtest.fake_input(connection,X.ButtonPress,1)
        connection.sync()
        try:until(lambda s:s.frame>before.frame)
        finally:
            xtest.fake_input(connection,X.ButtonRelease,1)
            connection.sync()
        until(lambda s:s.page==page and s.frame>=before.frame+2)
    def click_title(row,page):
        step=45 if unreal else 49.5
        click_row(0,134,round(.64*(311+row*step+(step-4)/2)),row,page)
    def click_pause(row,page):
        click_row(2,144,round(.64*(216+row*42+19.5)),row,page)
    def saved_companion(enabled):
        return profile() and struct.unpack_from('<I',save.read_bytes(),124)[0]==int(enabled)
    def test_missions(restart):
        def checkpoint(assist,completed=0):
            if not profile():return False
            raw=save.read_bytes()
            return (raw[:4]==b'TDS7' and struct.unpack_from('<II',raw,136)==(2,completed)
                    and struct.unpack_from('<I',raw,220)[0]==int(assist))
        def race(number,tag):
            """Drive the real game using the default assist. Check every driver's points."""
            until(lambda s:s.page==1 and s.driving)
            assert checkpoint(True,number-1)
            previous=struct.unpack_from('<8I',save.read_bytes(),144)
            keys=[connection.keysym_to_keycode(XK.string_to_keysym(k)) for k in ('w','Shift_L')]
            try:
                for k in keys:xtest.fake_input(connection,X.KeyPress,k)
                connection.sync()
                until(lambda s:s.driving and s.speed>35)
                shot(tag+'-race')
                # Software renderers may present fewer frames per second than
                # the game's time-step limit. Give the two-lap final twice as long.
                laps=2 if number==3 else 1
                until(lambda s:s.page==16,seconds=laps*(3600 if unreal else 1800))
            finally:
                for k in reversed(keys):xtest.fake_input(connection,X.KeyRelease,k)
                connection.sync()
            wait_for(lambda:checkpoint(True,number),60)
            raw=save.read_bytes()
            scores=struct.unpack_from('<8I',raw,144)
            order=struct.unpack_from('<8I',raw,176)
            assert sorted(order)==list(range(8))
            assert [scores[i]-previous[i] for i in order]==[15,12,10,8,6,4,2,1]
            lap,place,titles=struct.unpack_from('<fII',raw,208)
            assert 50<lap<240
            if number==3:
                assert place==1+sorted(order,key=lambda i:-scores[i]).index(0)
                assert titles==int(place==1)
            else:assert place==titles==0
            shot(tag+'-results')
            print(f'Round {number} P{order.index(0)+1}, {scores[0]} points, best lap {lap:.3f} s.',flush=True)
        if restart:
            assert checkpoint(championship,int(championship)),'The saved round, Formula or assist setting was lost'
            click_title(8,14)
            shot('resume-round')
            press('Return',1,when=lambda s:s.driving)
            if championship:
                shot('reverse-grid')
                race(2,'reverse')
                press('Return',1,when=lambda s:s.driving)
                shot('final-grid')
                race(3,'final')
                click_row(16,155,496,1,1)
                until(lambda s:not s.driving)
                shot('circuit-roam')
                assert checkpoint(True,3) and saved_companion(True)
            press('p',2)
            click_pause(11,0)
            print('Recovered and resumed the tournament from the main menu.',flush=True)
            return
        click_pause(8,14)
        shot('missions')
        click_row(14,151,460,0,15)
        shot('choose-formula')
        # Select a car explicitly. The mouse passes over other choices on
        # its way to Join tournament and should leave the selection intact.
        click_row(15,150,355,None,15)
        until(lambda s:s.selected==2)
        press('Up',15,when=lambda s:s.selected==1)
        press('Down',15,when=lambda s:s.selected==2)
        click_row(15,171,459,2,1)
        wait_for(lambda:checkpoint(True),60)
        shot('grid')
        press('w',1,hold_until=lambda s:s.driving and s.speed>12)
        shot('tournament')
        press('m',1)
        shot('circuit-map')
        press('m',1)
        press('f',1,when=lambda s:s.driving)
        wait_for(lambda:checkpoint(False),60)
        press('r',1,when=lambda s:abs(s.speed)<.1)
        press('p',2)
        click_pause(8,14)
        press('Return',1,when=lambda s:s.driving)
        press('p',2)
        print('Pointer selection, Formula launch, race map, assist, recovery and pause resume passed.',flush=True)
        if championship:
            click_pause(4,1)
            press('f',1,when=lambda s:s.driving)
            wait_for(lambda:checkpoint(True),60)
            race(1,'sprint')
            press('Escape',1,when=lambda s:not s.driving)
            press('p',2)
    def test_companion():
        # Coordinates are the centres of the buttons at 1024 x 576.
        click_title(7,0)
        wait_for(lambda:saved_companion(True))
        shot('nora-title')
        click_title(6,13)
        press('d',13,when=lambda s:s.selected==12)
        press('Down',13,when=lambda s:s.selected==13)
        shot('pin-point')
        press('f',13)
        for i in range(4):press('bracketright',13)
        shot('free-pin')
        press('f',13)
        click_row(13,160,220,13,1)
        wait_for(lambda:profile()[3]==13)
        shot('nora-campus')
        press('p',2)
        click_pause(7,2)
        wait_for(lambda:saved_companion(False))
        press('Right',2)
        wait_for(lambda:saved_companion(True))
        shot('nora-pause')
        click_pause(6,13)
        press('a',13,when=lambda s:s.selected==0)
        click_row(13,160,309,5,1)
        wait_for(lambda:profile()[3]==5)
        press('p',2)
        click_pause(6,13)
        for row in (78,66,54):
            press('a',13,when=lambda s:s.selected==row)
        shot('saadiyat-list')
        click_row(13,160,197,54,1)
        wait_for(lambda:profile()[3]==54)
        shot('louvre')
        press('p',2)
        click_pause(6,13)
        press('d',13,when=lambda s:s.selected==66)
        click_row(13,160,451,77,1)
        wait_for(lambda:profile()[3]==77)
        assert struct.unpack_from('<Q',save.read_bytes(),128)[0]&(1<<23)
        shot('airport')
        press('f',1,when=lambda s:s.driving and not s.door)
        shot('airport-car')
        press('p',2)
        click_pause(7,2)
        wait_for(lambda:saved_companion(False))
        press('Right',2)
        wait_for(lambda:saved_companion(True))
        click_pause(6,13)
        for row in (78,0):
            press('d',13,when=lambda s:s.selected==row)
        click_row(13,160,309,5,1)
        wait_for(lambda:profile()[3]==5)
        print('Nora toggled in both menus and in the car. Campus, Louvre and airport travel passed.',flush=True)
    loading_seen=False
    def find_game():
        nonlocal loading_seen
        if child.poll() is not None:raise RuntimeError('Game closed before loading')
        for wnd in root.query_tree().children:
            name=wnd.get_wm_name() or ''
            if 'Abu Dhabi' not in name:continue
            if unreal and ' | ' not in name:continue
            if 'Loading' not in name:return wnd
            if not attempt and not loading_seen and visible():
                shot('loading')
                loading_seen=True
    def visible():
        if child.poll() is not None:raise RuntimeError('Game closed before first frame')
        data=root.get_image(100,100,650,270,X.ZPixmap,0xffffffff)
        return max(ImageStat.Stat(Image.frombytes('RGB',(650,270),data.data,'raw','BGRX')).stddev)>16
    def shot(tag):
        if unreal and tag!='loading':
            # Window telemetry is set in the simulation tick. Wait for the
            # renderer and the X server to present that frame.
            stamp=until(lambda s:True).frame
            until(lambda s:s.frame>=stamp+2)
        data=root.get_image(0,0,1024,576,X.ZPixmap,0xffffffff)
        img=Image.frombytes('RGB',(1024,576),data.data,'raw','BGRX')
        assert max(ImageStat.Stat(img).stddev)>16,tag+' image was blank'
        if tag in ('title','reload'):check_title(img)
        if tag in ('title','reload') and not unreal:
            # At this camera the hair and face cover the tower at the right.
            # An unbound skinning stream used to leave only that tower visible.
            area=img.crop((803,154,859,218))
            # The realistic head covers a smaller area than the former model.
            # Count skin coverage independently of the shirt and glass behind it.
            warm=sum(r>b+14 and r>g+6 and r>45 for r,g,b in area.getdata())
            assert warm>area.width*area.height*.096, 'Title character is missing'
        img.save(screens/(tag+'.jpg'),quality=91)
        print('Captured',tag,flush=True)
    def close():
        wnd.send_event(protocol.event.ClientMessage(window=wnd,client_type=connection.intern_atom('WM_PROTOCOLS'),
                       data=(32,[connection.intern_atom('WM_DELETE_WINDOW'),X.CurrentTime,0,0,0])))
        connection.sync()
        assert child.wait(timeout=100 if unreal else 35)==0
    def waterfront():
        for key,place,tag in [('6',13,'42-entrance'),('7',14,'42-lab'),('8',15,'market'),
                              ('9',12,'marsa'),('0',16,'terminal')]:
            press(key,1)
            wait_for(lambda:profile()[3]==place,35)
            shot(tag)
        press('m',4,when=lambda s:s.selected==16)
        press('s',4,when=lambda s:s.selected==17)
        press('Return',1)
        wait_for(lambda:profile()[3]==17,35)
        shot('arts')
        print('Waterfront shortcuts, Arts Campus and saved travel point passed.',flush=True)
    def tours():
        press('p',2)
        press('Up',2,when=lambda s:s.selected==12)
        press('Up',2,when=lambda s:s.selected==11)
        press('Return',0)
        press('Up',0,when=lambda s:s.selected==10)
        press('Up',0,when=lambda s:s.selected==9)
        shot('tours')
        visitor=press('Return',13)
        until(lambda s:s.page==13 and s.frame>visitor.frame+4)
        # Visitor telemetry uses the three spare fields for the camera in metres.
        def near(x,y):
            return lambda s:(s.selected-x)**2+(s.pin-y)**2<25
        press('6',13,when=near(-2271,-1831))
        shot('visitor-campus')
        press('7',13,when=near(-2287,-1845))
        shot('visitor-lab')
        for key,tag in [('c','plan'),('h','controls'),('m','map')]:
            code=connection.keysym_to_keycode(XK.string_to_keysym(key))
            stamp=until(lambda s:s.page==13).frame
            xtest.fake_input(connection,X.KeyPress,code)
            connection.sync()
            try:
                until(lambda s:s.frame>=stamp+3)
                shot('visitor-'+tag)
            finally:
                xtest.fake_input(connection,X.KeyRelease,code)
                connection.sync()
        def moved(start):
            return lambda s:(s.selected-start.selected)**2+(s.pin-start.pin)**2+(s.grounded-start.grounded)**2>1
        for key in ('o','z','i','u','j','b'):
            initial=until(lambda s:s.page==13)
            scene=press(key,13,when=moved(initial))
            until(lambda s:s.page==13 and s.frame>=scene.frame+3)
            shot('visitor-'+key)
            press('BackSpace',13,when=near(-2287,-1845))
        press('Escape',0,when=lambda s:s.audio>0)
        shot('return-title')
        press('Return',1)
        shot('resume')
        print('Visited 42, opened all three overlays, played all six sequences, returned to Tideline and resumed.',flush=True)
    def explore():
        # Visit a different model via the garage. Test the key bindings through
        # actual input events, including the second entry key and exit in flight.
        menu=until(lambda s:s.page==10)
        for _ in range(14):
            if menu.selected==12:break
            next_row=(menu.selected+1)%14
            menu=press('s',10,when=lambda s:s.selected==next_row)
        assert menu.selected==12
        shot('falak')
        press('Return',1,when=lambda s:not s.driving)
        press('e',1,when=lambda s:s.driving and not s.door)
        wait_for(lambda:profile()[1] & (1<<12),35)
        launch=press('t',1)
        until(lambda s:s.frame>=launch.frame+20)
        shot('flight')
        check=press('f',1)
        still=until(lambda s:s.frame>=check.frame+5)
        assert still.driving and not still.door,'Exited a flying car'
        reset=press('r',1)
        # Recovery changes the car pose and the road contact points. Let the
        # wheels settle at the new location before asking for the door.
        until(lambda s:s.frame>=reset.frame+8 and s.driving and abs(s.speed)<.2)
        shot('back-on-road')
        press('e',1,when=lambda s:not s.driving and not s.door)
        shot('recovered')
        press('j',11,when=lambda s:s.selected==0)
        shot('jobs')
        press('Return',1,when=lambda s:not s.driving)
        shot('pickup')
        press('Tab',3,when=lambda s:s.selected==0)
        shot('events')
        press('Return',1,when=lambda s:s.driving)
        shot('trial')
        print('Garage travel, flight, recovery, courier and trial starts passed.',flush=True)
    for attempt in range(2):
        if unreal:
            # On a CPU-only CI display the first frame compiles Vulkan pipelines.
            # The parent bounds this startup itself and always reaps the game.
            args=['-Windowed','-ResX=1024','-ResY=576','-WinX=0','-WinY=0','-ForceRes','-NoVSync','-NoSplash',
                  '-NoThreadTimeout',
                  '-NoP4','-NoCrashReports','-AllowCPUDevices','-TideTestWindow','-TidePerformance',
                  '-SaveToUserDir','-UserDir='+str(home/'workspace'),'-stdout','-FullStdOutLogOutput']
        else:
            args=['--size','1024x576','--quality','0','--no-vsync']
        child=sp.Popen([executable,*args],env=env,cwd=home)
        try:
            # Both launches load the full regional scenery on the CPU before
            # the window changes from the loading screen to the game title.
            wnd=wait_for(find_game,900 if unreal else 360)
            wnd.set_input_focus(X.RevertToParent,X.CurrentTime)
            connection.sync()
            wait_for(visible,100)
            print('First frame ready',time.monotonic(),flush=True)
            ready=until(lambda s:s.frame>(9 if unreal else 2) and s.page==0 and s.audio>1)
            shot('title' if not attempt else 'reload')
            if attempt:
                if activities:
                    test_missions(True)
                    assert saved_companion(True),'Nora was not restored from backup'
                    click_title(7,0)
                    wait_for(lambda:saved_companion(False))
                click_title(4,5)
                if activities:test_time_settings()
                shot('settings')
                press('Escape',0)
                click_title(0,1)
            elif activities:
                test_companion()
            else:
                press('Return',1)
            wait_for(profile)
            if not attempt:
                shot('walk')
                press('k',1,when=lambda s:s.motion==12)
                until(lambda s:s.motion==11)
                press('x',1,when=lambda s:s.motion==14)
                until(lambda s:s.motion in (0,11))
                if activities:test_guard()
                press('y',1)
                shot('midday')
                press('f',1,when=lambda s:s.driving and not s.door)
                wait_for(lambda:profile()[1]!=0,20)
                shot('drive')
                press('bracketright',1)
                shot('track')
                press('bracketleft',1)
                press('w',1,hold_until=lambda s:s.speed>9)
                press('space',1,hold_until=lambda s:abs(s.speed)<.2)
                press('f',1,when=lambda s:not s.driving and not s.door)
                shot('exit')
                test_on_foot()
                assert until(lambda s:s.audio>ready.audio).audio>ready.audio
                press('m',4)
                shot('map')
                press('d',4,when=lambda s:s.selected==12)
                shot('mina')
                press('d',4,when=lambda s:s.selected==20)
                shot('planner')
                press('Return',1,when=lambda s:s.pin==20)
                press('m',4)
                press('f',1,when=lambda s:s.pin==-1)
                if activities:
                    waterfront()
                    # Resume the original boulevard position for the garage test.
                    press('m',4)
                    press('a',4,when=lambda s:s.selected==0)
                    for number in range(1,6):press('Down',4,when=lambda s:s.selected==number)
                    press('Return',1)
                if photo:
                    press('F2',9)
                    press('F12',9)
                    def saved_photo():
                        pattern='**/Screenshots/**/*.png' if unreal else 'Pictures/Tideline/*.png'
                        for item in home.glob(pattern):
                            try:
                                with Image.open(item) as picture:picture.verify()
                                return item
                            except (OSError,SyntaxError):pass
                    png=wait_for(saved_photo,75)
                    with Image.open(png) as img:
                        img.load()
                        assert img.size==(1024,576) and max(ImageStat.Stat(img).stddev)>16
                        if 'A' in img.getbands():assert img.getchannel('A').getextrema()[1]>0
                        img.convert('RGB').save(screens/'photo.jpg',quality=92)
                    press('Escape',1)
                press('p',2)
                shot('pause')
                if activities:test_missions(False)
                close()
                places,garage,travel,place=profile()
                print('Saved',places,garage,travel,place,flush=True)
                assert garage & (1<<5) and travel>1
                assert struct.unpack_from('<I',save.read_bytes(),20)[0]==4,'Midday was not saved'
                backup=Path(str(save)+'.backup')
                assert save.resolve().is_relative_to(home) and backup.read_bytes()==save.read_bytes()
                save.write_bytes(save.read_bytes()[:4]+b'truncated')
            else:
                press('g',10)
                shot('garage')
                assert profile()[1]==garage and profile()[2]>=travel
                if activities:
                    explore()
                    if unreal:tours()
                    garage|=1<<12
                close()
                assert profile()[1]==garage and profile()[2]>=travel
                assert backup.read_bytes()==save.read_bytes()
                assert struct.unpack_from('<I',save.read_bytes(),20)[0]==4,'Did not restore time of day'
                print('Restored progress and midday lighting after a damaged save. Both copies refreshed.',flush=True)
        finally:
            if child.poll() is None:
                child.terminate()
                try:child.wait(timeout=15)
                except sp.TimeoutExpired:
                    child.kill()
                    child.wait()

if __name__=='__main__':
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--launcher',type=Path)
    ap.add_argument('--captures',type=Path,help='Directory for the captured test frames')
    ap.add_argument('--skip-photo',action='store_true')
    ap.add_argument('--activities',action='store_true',help='Also test Missions, Formula, flight, jobs, time trials and save recovery')
    ap.add_argument('--championship',action='store_true',help='Include activities and drive all four laps, restarting the game after round one')
    ap.add_argument('--unreal',action='store_true',help='Test the cooked Unreal game with Mesa lavapipe')
    opts=ap.parse_args()
    launcher=opts.launcher or Path.home()/'.local/bin'/('tideline-unreal' if opts.unreal else 'tideline')
    out=opts.captures or ROOT/'.work'/('desktop-ue' if opts.unreal else 'desktop')
    out.mkdir(parents=True,exist_ok=True)
    with tempfile.TemporaryDirectory() as home,private_display(Path(home)) as (conn,environment):
        if opts.unreal:
            icd=next(Path('/usr/share/vulkan/icd.d').glob('lvp_icd*.json'))
            environment.update(VK_DRIVER_FILES=str(icd),VK_ICD_FILENAMES=str(icd),TD_GPU='auto',
                               SDL_AUDIODRIVER='dummy',PULSE_SERVER='unix:'+home+'/no-audio')
        check_session(launcher.absolute(),conn,environment,out,not opts.skip_photo,opts.unreal,
                      opts.activities or opts.championship,opts.championship)
    print('Live input, walking, running, jumping, audio callbacks, window events and persistent progress passed.')
