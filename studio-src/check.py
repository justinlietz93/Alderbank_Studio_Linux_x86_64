"""Run the actual studio launcher in an isolated profile. No third-party modules."""
import os, json, hashlib, shutil, struct, subprocess, tempfile
from pathlib import Path
BASE=Path(__file__).resolve().parents[1]
def hashbytes(x):
    return hashlib.sha256(x).hexdigest()
def rgb(path):
    data=path.read_bytes()
    if data[:2]==b'P6':
        return data.split(b'\n',3)[3]
    assert data[:2]==b'BM'
    w,h=struct.unpack_from('<ii',data,18)
    stride=(w*3+3)&~3
    bgr=b''.join(data[54+y*stride:54+y*stride+3*w] for y in reversed(range(h)))
    raw=bytearray(len(bgr))
    raw[0::3]=bgr[2::3];raw[1::3]=bgr[1::3];raw[2::3]=bgr[0::3]
    return bytes(raw)
def verify(tmp):
    game=tmp/'Game copy'
    game.mkdir()
    for directory in ('lib','bin','assets','workshop'):
        shutil.copytree(BASE/directory,game/directory)
    shutil.copy2(BASE/'Alderbank-Studio',game)
    fixture=Path('evidence/views/settlement-scale-world.json')
    (game/fixture.parent).mkdir(parents=True)
    shutil.copy2(BASE/fixture,game/fixture)
    env=dict(os.environ,SDL_VIDEODRIVER='offscreen',SDL_AUDIODRIVER='dummy')
    for var in ('HOME','XDG_CONFIG_HOME','XDG_CACHE_HOME','XDG_DATA_HOME','XDG_RUNTIME_DIR','XDG_STATE_HOME'):
        dest=tmp/var;dest.mkdir(mode=0o700)
        env[var]=str(dest)
    profile=game/'studio-saves'
    def run(commands,change=None):
        script=tmp/'input.replay'
        script.write_text('resize 1600 900\nwait 4\nmove-pointer -1 -1\nkey f2\n'+commands.strip()+'\nquit\n')
        with subprocess.Popen([game/'Alderbank-Studio','--replay',script],cwd=tmp,env=env,
                stdout=subprocess.PIPE,stderr=subprocess.STDOUT,text=True) as process:
            output=[]
            for line in process.stdout:
                output.append(line)
                if change and '  wait 500' in line:change()
            log=''.join(output)
            assert process.wait(timeout=20)==0 and '  quit ' in log,log
            return log
    run('''
key 1
capture far.ppm
key 2
capture yard.ppm
key 3
capture near.ppm
key v
capture mesh.ppm
key g
capture hidden.ppm
key g
key c
capture autumn.ppm
key v
capture restore.ppm
key 1
key h
key v
key c
drag 500 300 218 300
move-pointer -1 -1
wait 4
capture shown.ppm
key f4
key v
capture clean.ppm
''')
    source=json.loads((BASE/'studio-src/verified-original.json').read_text())
    for row in source['camera_views']:
        if row['name'] in ('far','yard','near'):
            assert hashbytes(rgb(tmp/(row['name']+'.ppm')))==row['rgb_sha256']
    assert rgb(tmp/'near.ppm')==rgb(tmp/'hidden.ppm')==rgb(tmp/'restore.ppm')
    assert len({hashbytes(rgb(tmp/(k+'.ppm'))) for k in ['near','mesh','autumn']})==3
    shot=next((profile/'studies').glob('pair-*'))
    assert rgb(shot/'B.bmp')==rgb(tmp/'shown.ppm')
    assert rgb(shot/'A.bmp')==rgb(tmp/'clean.ppm')
    assert (profile/'world.json').read_bytes()==(BASE/fixture).read_bytes()
    print('PASS   Three original RGB views, prop, paint, restored image and both captures across the player')
    log=run('''
key 1
tile 8 14
key p
key t
key f
key c
key escape
move-pointer -1 -1
key h
capture placed.ppm
''')
    assert 'Prop at 8 14' in log,log
    options=(profile/'studio.ini').read_text()
    assert options.strip()=='studio1 8 14 1 1 1 1 1',options
    run('key h\ncapture reopened.ppm')
    assert rgb(tmp/'placed.ppm')==rgb(tmp/'reopened.ppm')
    print('PASS   Relocate, turn, switch pace, paint and reopen')
    kit=game/'workshop'
    paint=kit/'paint.ini'
    paint.write_bytes((kit/'original.ini').read_bytes())
    def invalidate():
        paint.write_text('canopy1  invalid\n')
    log=run('''
key h
capture valid.ppm
wait 500
key f3
key h
capture rejected.ppm
key f4
''',invalidate)
    assert 'expected RRGGBB' in log,log
    assert rgb(tmp/'valid.ppm')==rgb(tmp/'rejected.ppm')
    last=sorted((profile/'studies').glob('pair-*'))[-1]
    assert (last/'workshop/paint.ini').read_bytes()==(kit/'original.ini').read_bytes()
    assert rgb(last/'B.bmp')==rgb(tmp/'valid.ppm')
    paint.write_bytes((BASE/'workshop/paint.ini').read_bytes())
    def repaint():
        paint.write_bytes((kit/'original.ini').read_bytes())
    log=run('''
key h
capture pre.ppm
wait 500
key f3
key h
capture post.ppm
''',repaint)
    assert 'Studio kit loaded:' in log
    assert rgb(tmp/'pre.ppm')!=rgb(tmp/'post.ppm')==rgb(tmp/'valid.ppm')
    print('PASS   Live palette edit, rejected invalid edit, last valid files captured, successful retry')
    run('''
key 1
key s
settle
key f
key a
settle
key f
key d
settle
key f
key w
settle
''')
    world=(profile/'world.json').read_bytes()
    assert json.loads(world)['turn']==146
    run('key f\nkey f\nkey f')
    assert (profile/'world.json').read_bytes()==world
    assert all(not list((tmp/x).iterdir()) for x in env if x in ('HOME','XDG_CACHE_HOME','XDG_CONFIG_HOME','XDG_DATA_HOME','XDG_STATE_HOME'))
    assert not (game/'saves').exists()
    print('PASS   Four accepted walking steps, three pacing presets, profile persistence and isolated storage')
if __name__=='__main__':
    with tempfile.TemporaryDirectory(dir=BASE.parent,prefix='alderbank-check-') as folder:
        verify(Path(folder))
