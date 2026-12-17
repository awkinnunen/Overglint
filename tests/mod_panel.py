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
const data={};
start({type:'start',icon:el,data,ports:[{symbol:'mode',value:1},{symbol:'enable_low',value:-1}]},{set_port_value:(k,v)=>changes.push([k,v])});
if(location.hash==='#test'){
 function check(v){if(!v)throw Error('test failed')}
 const find=q=>el.find(q)[0];
 const change=(symbol,value)=>start({type:'change',data,symbol,value});
 const nav=find('nav').getBoundingClientRect();
 check(nav.y>find('header').getBoundingClientRect().bottom);
 check(el.find('.meter').length===8);
 check(Math.abs(nav.x+nav.width/2-442)<.5);
 check(document.elementFromPoint(800,38).closest('[mod-role=bypass]'));
 check(el.find('[mod-role=input-audio-port]').length===2&&el.find('[mod-role=output-audio-port]').length===2);
 check(find('[mod-role=drag-handle]'));
 find('[data-all=U]').click();check(changes[0].join()==='mode,0');
 check(find('#od0').textContent==='−30.0'&&find('#od3').textContent==='−54.0');
 check(find('[data-k=d1]').max==='36'&&find('[data-k=exciter]').max==='11');
 change('exciter',120);check(find('#oexciter').textContent==='11.0 / 11');
 change('dyno_amount',45);
 find('nav button:last-child').click();check(changes.at(-1).join()==='dyno_route,2');
 check(find('.route svg').getAttribute('aria-label')==='Upward Comp then Dyno');
 find('[data-on=D0]').click();check(changes.at(-1).join()==='dyno_on_low,0');
 check(find('.route svg').getAttribute('aria-label')==='Upward Comp only');
 for(const [k,symbol,value] of [['u','drive',-5],['d','dyno_master',-35],['d1','dyno_mid',-5],['output','output',-5],['exciter','exciter',10.5],['d1','dyno_mid',36],['d1','dyno_mid',-5]]){
   const input=find('[data-k='+k+']');input.value=k==='u'?-35:value;input.oninput();
   check(changes.at(-1).join()===symbol+','+(symbol==='exciter'?115:value));
 }
 const n=changes.length;
 change('added_low',-12);change('dyno_delta_mid',-36);change('dyno_master',-28);change('dyno_route',0);
 check(changes.length===n&&find('#od1').textContent==='−33.0');
 check(find('.route svg').getAttribute('aria-label')==='Upward Comp only');
 check(el.find('.d .meter')[1].style.getPropertyValue('--level')==='50%');
 check(el.find('.u .meter')[1].style.getPropertyValue('--level')==='0%');
 change(':bypass',1);check(find('.power-label').textContent==='Bypass');
 document.body.insertAdjacentHTML('beforeend','<i style="position:fixed;left:0;top:0;width:5px;height:5px;background:#1dea78;z-index:9999"></i>');
}else el.css('transform',location.hash==='#small'?'scale(.5)':'scale(2)');
</script>'''
with TemporaryDirectory() as work:
    path=Path(work)/'preview.html'
    path.write_text(page)
    for mode,width,height,name in [('test',884,656,'test'),('full',1768,1312,'screenshot'),('small',442,328,'thumbnail')]:
        out=Path(work)/(name+'.png')
        subprocess.run(['firefox','--headless','--no-remote','--profile',work,'--window-size',f'{width},{height}','--screenshot',str(out),path.as_uri()+'#'+mode],check=True,capture_output=True,timeout=25)
        if mode=='test': assert Image.open(out).getpixel((1,1))[:3]==(29,234,120)
        else: (gui/out.name).write_bytes(out.read_bytes())
