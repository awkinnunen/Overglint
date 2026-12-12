/* SPDX-License-Identifier: GPL-3.0-or-later */
function (event, funcs) {
    var state = event.data;
    if (event.type === "change" && state.draw) {
        if (Number.isFinite(event.value)) {
            state.values[event.symbol] = event.value;
            if (!state.pending) { state.pending = true; requestAnimationFrame(state.draw); }
        }
        return;
    }
    if (event.type !== "start") return;
    var canvas = event.icon.find("canvas")[0], c = canvas.getContext("2d");
    var v = state.values = {mode:1, drive:0, mix:100, exciter:0};
    var trims=["threshold_low","threshold_mid","threshold_presence","threshold_air"];
    var switches=["enable_low","enable_mid","enable_presence","enable_air"];
    switches.forEach(function(s){v[s]=-1;});
    function enabled(i) {
        return v[switches[i]]<-.5 ? i>=2 || v.mode<.5 : v[switches[i]]>=.5;
    }
    function write(s,value) { v[s]=value; funcs.set_port_value(s,value); }
    trims.forEach(function(s){v[s]=0;});
    event.ports.forEach(function (p) { v[p.symbol] = p.value; });
    var cream = "#f5f2e7", mint = "#70d6ce", amber = "#f0b765";
    function rect(x,y,w,h,color) { c.fillStyle=color; c.fillRect(x,y,w,h); }
    function label(value,x,y,size,color) {
        c.fillStyle=color; c.font=size+"px Arial"; c.textAlign="center"; c.fillText(value,x,y);
    }
    state.draw = function () {
        state.pending=false; c.setTransform(2,0,0,2,0,0); c.clearRect(0,0,640,486);
        ["All Bands","Upper Bands"].forEach(function (s,i) {
            var active=switches.every(function(_,band){return enabled(band)===(i===0 || band>=2);});
            rect(405+102*i,28,101,39,active?mint:"#27363f");
            label(s,455+102*i,52,14,active?"#102831":cream);
        });
        var angle=(135+270*(18-v.drive)/36)*Math.PI/180;
        c.strokeStyle=amber; c.lineWidth=5; c.beginPath(); c.arc(162,197,60,Math.PI*.75,angle); c.stroke();
        c.beginPath(); c.lineWidth=3; c.moveTo(162+44*Math.cos(angle),197+44*Math.sin(angle));
        c.lineTo(162+52*Math.cos(angle),197+52*Math.sin(angle)); c.stroke();
        label((-40-v.drive).toFixed(1),162,201,29,cream); label("dBFS",162,218,10,cream);
        [v.mix/100,v.exciter/100].forEach(function (n,i) {
            var y=152+i*94; rect(330,y-2,273*n,5,mint); rect(326+273*n,y-8,8,17,cream);
            label(Math.round(i ? v.exciter : v.mix)+" %",565,y-22,19,cream);
        });
        ["added_low","added_mid","added_presence","added_air"].forEach(function (s,i) {
            var n=Math.max(0,Math.min(1,((v[s]===undefined?-72:v[s])+72)/72));
            var left=30+148*i, offset=v[trims[i]], ink=enabled(i)?cream:"#b2b9b4";
            rect(left,330,30,22,enabled(i)?mint:"#454c49");
            label(enabled(i)?"ON":"OFF",left+15,345,10,enabled(i)?"#102831":cream);
            event.icon.find('[data-key="'+switches[i]+'"]').attr("aria-pressed",String(enabled(i)));
            rect(left,357,132*n,6,i<2?mint:amber);
            label((-40-v.drive+offset).toFixed(1),left+66,426,17,ink);
            rect(left+132*(18+offset)/36-3,430,6,11,ink);
        });
    };
    state.draw();
    event.icon.find(".overglint-control").each(function () {
        var b=this, key=b.dataset.key;
        var s=({Threshold:"drive",Mix:"mix",Exciter:"exciter"})[key];
        var band=trims.indexOf(key), left=band>=0?30+148*band:330, width=band>=0?132:273;
        if(band>=0)s=key;
        var lo=band>=0?-18:s==="drive"?-18:0, hi=band>=0?18:s==="drive"?18:100;
        var start,scale,x,y;
        function set(n) {
            v[s]=Math.max(lo,Math.min(hi,n)); funcs.set_port_value(s,v[s]); state.draw();
        }
        function slide(e) {
            if (s==="drive") set(start+(e.clientY-y)*scale*(hi-lo)/(e.shiftKey?1500:150));
            else if(e.shiftKey) set(start+(e.clientX-x)*scale*(hi-lo)/(10*width));
            else set(lo+((e.clientX-canvas.getBoundingClientRect().left)*scale-left)*(hi-lo)/width);
        }
        if (!s) {
            b.onclick=function(e){
                e.stopPropagation();
                var i=switches.indexOf(key);
                if(i>=0) write(key,enabled(i)?0:1);
                else {
                    write("mode",key==="Upper Bands"?1:0);
                    switches.forEach(function(port){if(v[port]!==-1)write(port,-1);});
                }
                state.draw();
            };
        }
        b.onpointerdown=function(e) {
            if(e.button!==0)return;
            e.stopPropagation();
            if(!s)return;
            b.setPointerCapture(e.pointerId); start=v[s]; x=e.clientX; y=e.clientY;
            scale=640/canvas.getBoundingClientRect().width;
            if(s!=="drive" && !e.shiftKey)slide(e);
        };
        b.onmousedown=function(e){e.stopPropagation();};
        b.onpointermove=function(e){if(s && b.hasPointerCapture(e.pointerId))slide(e);};
        b.ondblclick=function(e){e.stopPropagation(); if(s)set(s==="mix"?100:0);};
        b.addEventListener("wheel",function(e){
            if(!s)return;
            e.preventDefault();e.stopPropagation();
            set(v[s]-Math.sign(e.deltaY)*(s==="drive"?-0.5:s==="mix"?1:0.5)*(e.shiftKey?0.1:1));
        },{passive:false});
    });
}
