.pragma library
function luminance(hex) {
    let channels=[1,3,5].map(i=>parseInt(hex.substr(i,2),16)/255)
    channels=channels.map(v=>v<=0.04045?v/12.92:Math.pow((v+0.055)/1.055,2.4))
    return channels[0]*0.2126+channels[1]*0.7152+channels[2]*0.0722
}
function contrast(a,b){let x=luminance(a),y=luminance(b);return (Math.max(x,y)+0.05)/(Math.min(x,y)+0.05)}
function validate(accent,base,surface){
    let colors=[accent,base,surface].map(v=>String(v).trim().toLowerCase())
    if(!colors.every(v=>/^#[0-9a-f]{6}$/.test(v)))return {valid:false,error:"Use cores no formato #RRGGBB."}
    if(contrast(colors[0],"#10170b")<4.5||contrast(colors[0],colors[1])<3||contrast(colors[0],colors[2])<3
       ||contrast("#b6c2b1",colors[1])<4.5||contrast("#b6c2b1",colors[2])<4.5)
        return {valid:false,error:"Escolha um destaque claro e fundos escuros para manter a legibilidade."}
    return {valid:true,accent:colors[0],base:colors[1],surface:colors[2],error:""}
}

// Shared roles for the Modern presentation. Theme accents and wallpapers stay in the catalog.
function mix(a, b, weight) {
    return Qt.rgba(a.r+(b.r-a.r)*weight, a.g+(b.g-a.g)*weight, a.b+(b.b-a.b)*weight, 1)
}
function roles(spec, accent, surface, text, muted, customized) {
    const chrome = mix(surface, accent, spec.lite ? 0.025 : 0.12)
    return {
        titleBar: spec.gradientTop || chrome,
        navigation: spec.lite ? surface : Qt.rgba(chrome.r, chrome.g, chrome.b, 0.85),
        menu: mix(surface, accent, 0.09),
        selection: spec.selection && !customized ? spec.selection : mix(surface, accent, 0.25),
        hover: mix(surface, accent, 0.15),
        pressed: mix(surface, accent, 0.23),
        disabledText: mix(muted, surface, 0.25),
        accentText: luminance(String(accent)) > 0.179 ? "#000000" : "#ffffff",
        border: Qt.rgba(accent.r, accent.g, accent.b, 0.42),
        divider: Qt.rgba(muted.r, muted.g, muted.b, 0.22),
        primaryText: text,
        secondaryText: muted
    }
}
