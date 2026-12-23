@prefix atom: <http://lv2plug.in/ns/ext/atom#> .
@prefix patch: <http://lv2plug.in/ns/ext/patch#> .
@prefix urid: <http://lv2plug.in/ns/ext/urid#> .
<urn:plugarikehitys:a-stretch#meterFrame> a lv2:Parameter ;
    rdfs:label "Meter frame" ; rdfs:range atom:Vector .
<urn:plugarikehitys:a-stretch> lv2:optionalFeature urid:map ;
    patch:readable <urn:plugarikehitys:a-stretch#meterFrame> ;
    lv2:port
    [ a lv2:InputPort, atom:AtomPort ;
        lv2:index 37 ; lv2:symbol "display_request" ;
        lv2:name "Meter display request" ; lv2:designation lv2:control ;
        lv2:portProperty lv2:connectionOptional ; atom:bufferType atom:Sequence ;
        atom:supports patch:Message ],
    [ a lv2:OutputPort, atom:AtomPort ;
        lv2:index 38 ; lv2:symbol "display_notify" ;
        lv2:name "Meter frames" ; lv2:designation lv2:control ;
        lv2:portProperty lv2:connectionOptional ; atom:bufferType atom:Sequence ;
        atom:supports patch:Message ] .
