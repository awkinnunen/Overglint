"""Render MOD previews with Firefox and verify control hit targets."""
from pathlib import Path
from tempfile import TemporaryDirectory
import subprocess,os
from PIL import Image
gui=Path(__file__).resolve().parents[1]/'modgui'
ui=Path(os.environ['MOD_UI_HTML'])
js=''.join('<script>'+(ui/'js'/file).read_text()+'</script>' for file in
           ['lib/jquery-1.9.1.min.js','lib/jquery.mousewheel.min.js','lib/mustache.js','modgui.js'])
css=(gui/'style.css').read_text().replace('{{{cns}}}','_preview').replace('/resources/panel.png{{{ns}}}',(gui/'panel.png').as_uri())
page='<meta charset=utf-8><style>'+ (ui/'css/pedals.css').read_text()+css+'</style><style>body{margin:0}#p{transform-origin:0 0}</style><div id=p></div>'+js
page+='<script type="text/template" id=t>'+ (gui/'icon.html').read_text()+'</script><script>var start='+ (gui/'editor.js').read_text()+''';
const el=$('#p'), effect={ports:{audio:{input:[{symbol:'in_l'},{symbol:'in_r'}],output:[{symbol:'out_l'},{symbol:'out_r'}]}}};
el.html(Mustache.render($('#t').html(),{effect:effect,cns:'_preview'}));
let changes=[];
start({type:'start',icon:el,data:{},ports:[]},{set_port_value:(k,v)=>changes.push([k,v])});
if(location.hash==='#test'){
 const b=el.find('[mod-role=bypass]'), led=el.find('[mod-role=bypass-light]');
 if(document.elementFromPoint(326,47)!==b[0])throw Error('bypass blocked');
 if(el.find('[mod-role=input-audio-port]').length!==2||el.find('[mod-role=output-audio-port]').length!==2)throw Error('ports');
 el.find('[data-key="All Bands"]')[0].click();
 if(changes[0][0]!=='mode'||changes[0][1]!==0)throw Error('mode');
 if(!el.find('[mod-role=drag-handle]').length)throw Error('drag');
 document.body.insertAdjacentHTML('beforeend','<i style="position:fixed;left:0;top:0;width:5px;height:5px;background:#1dea78;z-index:9999"></i>');
}else el.css('transform',location.hash==='#small'?'scale(.5)':'scale(2)');
</script>'''
with TemporaryDirectory() as work:
    path=Path(work)/'preview.html'
    path.write_text(page)
    for mode,width,height,name in [('test',640,486,'test'),('full',1280,972,'screenshot'),('small',320,243,'thumbnail')]:
        out=Path(work)/(name+'.png')
        subprocess.run(['firefox','--headless','--no-remote','--profile',work,'--window-size',f'{width},{height}','--screenshot',str(out),path.as_uri()+'#'+mode],check=True,capture_output=True,timeout=25)
        if mode=='test': assert Image.open(out).getpixel((1,1))[:3]==(29,234,120)
        else: (gui/out.name).write_bytes(out.read_bytes())
