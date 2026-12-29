import tempfile, sys, subprocess, json, re, os
from pathlib import Path
binary = Path(sys.argv[1]).resolve()
version = sys.argv[2]
with tempfile.TemporaryDirectory() as d:
    out=Path(d)/"export.json"
    def run(*args, profile='a', ok=True):
        p=subprocess.run([binary,'--data-dir',Path(d)/profile,*args],text=True,capture_output=True,timeout=50)
        assert (p.returncode==0)==ok, (args,p.returncode,p.stderr)
        for line in p.stderr.splitlines():
            assert re.match(r'^\d{4}-\d\d-\d\d \d\d:\d\d:\d\d ',line),line
        assert '\x1b' not in p.stderr
        return p
    for opt in ['--verison','--version']:
        assert run(opt).stdout.strip()==version
    helptext=run('-h').stdout
    for flag in ['--version','--verison','--data-dir','--dav','-color','Examples:','default']:
        assert flag in helptext
    for flag in ['-d','-v','--debug','-debug']:
        assert '[DEBUG]' in run(flag,'-color','export',out).stderr
    url="https://localhost:18443/"
    page=run('-d',url+"index.html")
    assert 'First page' in page.stdout and '[1] '+url+'next' in page.stdout
    assert 'HTTP 200' in page.stderr
    run('home',url)
    run('bookmark',url+'next')
    run('export',out)
    run('import',out,profile='b')
    assert run('bookmarks',profile='b').stdout.strip()==url+'next'
    cfg=json.loads(out.read_text())
    assert set(cfg)=={'home','bookmarks','zoom','schema','javascript'}
    out.write_text('{"schema":2}')
    run('import',out,ok=False)
    assert run('bookmarks').stdout.strip()==url+'next'
    os.environ.update(MB_DAV_URL=url+"dav/"+binary.name+".json",MB_DAV_USER="ci",MB_DAV_PASSWORD="ci-fixture")
    assert 'push' in run('sync').stderr
    run('pull',profile='c')
    assert run('bookmarks',profile='c').stdout.strip()==url+'next'
    run('bookmark',url+'other')
    run('sync')
    run('bookmark',url+'local',profile='c')
    assert 'conflict' in run('sync',profile='c',ok=False).stderr
    run('pull',profile='c')
    assert 'other' in run('bookmarks',profile='c').stdout
    assert 'same' in run('sync',profile='c').stderr
    os.environ['MB_DAV_PASSWORD']='wrong'
    assert '401' in run('sync',ok=False).stderr
    print(binary.name,version,"TLS, WebDAV, settings, reader, CLI passed")
