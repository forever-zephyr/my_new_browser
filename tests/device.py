import os, subprocess, re, time, xml.etree.ElementTree as ET
def tree():
    subprocess.run(['adb','shell','uiautomator','dump','/sdcard/test.xml'],check=True)
    xml=subprocess.check_output(['adb','exec-out','cat','/sdcard/test.xml'])
    return list(ET.fromstring(xml).iter('node'))
def click(label):
    item=next(n for n in tree() if label in (n.get('content-desc'),n.get('text')))
    x,y,u,v=map(int,re.findall(r'\d+',item.get('bounds')))
    subprocess.run(['adb','shell','input','tap',str((x+u)//2),str((y+v)//2)],check=True)
    time.sleep(1)
nodes=tree()
assert any('My New Browser  '+os.environ['GITHUB_REF_NAME'][1:] in n.get('text','') for n in nodes)
assert any(n.get('class')=='android.webkit.WebView' for n in nodes)
click('新标签')
assert any(n.get('content-desc')=='标签页' and n.get('text')=='2' for n in tree())
click('菜单')
assert any(n.get('text')=='WebDAV 同步' for n in tree())
click('浏览器内核')
info=next(n.get('text') for n in tree() if n.get('text','').startswith('Android 系统 WebView'))
assert re.search(r'版本 \d+\.',info),info
assert '不内置独立的 Chromium' in info
print(info)
print('Verified JNI version, Android WebView, second tab and settings menu')
