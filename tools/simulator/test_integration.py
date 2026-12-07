"""Real SDL dummy-driver, local directory and native module integration checks."""
import argparse
import pathlib
import shutil
import subprocess
import tempfile
import struct
from make_demo_art import write_bmp

p = argparse.ArgumentParser()
p.add_argument('--console', required=True)
p.add_argument('--module', required=True)
p.add_argument('--platform',required=True)
a = p.parse_args()
exe = str(pathlib.Path(a.console).resolve())
module = pathlib.Path(a.module).resolve()
with tempfile.TemporaryDirectory(prefix='pixelica-console-') as tmp:
    root = pathlib.Path(tmp) / 'games 한글'
    root.mkdir()
    saves = pathlib.Path(tmp) / 'saves'
    titles = ['Moonlight Valley', 'Forest', 'Road Trip', 'Starlight', 'Puzzle', 'Ocean', '한글 게임']
    colors = ['7595BD', '85AD98', 'BBA27C', 'AC99C3', 'C8B472', '91A8BA', 'B98E9F']
    for i, (title, color) in enumerate(zip(titles, colors)):
        d = root / f'{i:02d}'
        d.mkdir()
        shutil.copy2(module, d / module.name)
        write_bmp(d/"art"/"icon.bmp",i)
        (d/'game.ini').write_text(f'id=game{i:02d}\ntitle={title}\nlibrary={module.name}\ncolor={color}\nicon=art/icon.bmp\nformat=1\nprofile=pixellica-dual-v1\nabi=1\nplatform={a.platform}\ntop=320x240\nbottom=320x80\nfps=60\ninput=buttons\n', encoding='utf-8')
    # A noncompliant game is excluded with a specific profile reason.
    wrong=root/'wrong-profile';wrong.mkdir()
    manifest=(root/'00/game.ini').read_text().replace('id=game00','id=wrong').replace('top=320x240','top=640x480')
    (wrong/'game.ini').write_text(manifest)
    bad = root/'bad'; bad.mkdir()
    (bad/'game.ini').write_text('id=bad\ntitle=Bad\nlibrary=../escape.so\n')
    def run(*args):
        result = subprocess.run([exe, '--games', str(root), '--save-root', str(saves), '--hidden', *args],
                                capture_output=True, text=True, timeout=25)
        if result.returncode:
            raise AssertionError(result.stdout + result.stderr)
        return result.stdout
    page_capture = pathlib.Path(tmp)/'page.bmp'
    assert 'games=7 page=2/2 items=2 selected=6' in run('--select', '6', '--frames', '2', '--capture', str(page_capture))
    def pixel(file,x,y):
        data=file.read_bytes();offset=struct.unpack_from('<I',data,10)[0]
        w,h=struct.unpack_from('<ii',data,18);bpp=struct.unpack_from('<H',data,28)[0]
        assert bpp in (24,32) and (w,abs(h))==(800,1040)
        row=y if h<0 else h-1-y;stride=((w*bpp+31)//32)*4
        at=offset+row*stride+x*(bpp//8)
        b,g,r=data[at:at+3];return (r<<16)|(g<<8)|b
    for slot in range(2,6):
        assert pixel(page_capture,64+slot*114+49,695)==0xD4DEE7, 'empty slot not drawn'
    play_capture=pathlib.Path(tmp)/'play.bmp'
    run('--play','--frames','8','--capture',str(play_capture))
    assert pixel(play_capture,100,670)!=0xDDE5ED, 'HOME menu leaked into game lower display'
    assert pixel(play_capture,100,670)!=0, 'sample lower screen is blank'
    assert 'games=7 page=2/2 items=2 selected=7' in run('--select', '7', '--all', '--frames', '2')
    assert 'self-test passed' in run('--self-test')
    # A separate process reads and continues the sample's own checkpoint.
    assert 'self-test passed' in run('--self-test')
    assert list(saves.rglob('*.pxsv')), 'sample did not write a checkpoint'
    # A copied standalone runtime discovers its adjacent games/ from an unrelated cwd.
    moved=pathlib.Path(tmp)/'MovedConsole';moved.mkdir()
    shutil.copy2(exe,moved/pathlib.Path(exe).name)
    shutil.copytree(pathlib.Path(exe).parent/'console-assets',moved/'console-assets')
    shutil.copytree(root/'00',moved/'games'/'my-game')
    result=subprocess.run([str(moved/pathlib.Path(exe).name),'--save-root',str(saves),'--self-test'],
        cwd=tmp,capture_output=True,text=True,timeout=25)
    assert result.returncode==0 and 'games=1' in result.stdout,result.stdout+result.stderr
    empty = pathlib.Path(tmp)/'empty'; empty.mkdir()
    result = subprocess.run([exe, '--games', str(empty), '--save-root', str(saves), '--hidden', '--frames', '1'],
                            capture_output=True, text=True, timeout=25)
    assert result.returncode == 0 and 'games=0 page=1/1 items=1' in result.stdout
print('console: 7-game paging, all-games, invalid manifest, UTF-8 paths, empty catalog and process restart passed')
