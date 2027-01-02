.pragma library
// Coordinates and hit shapes belong to each curated skin, never to the renderer.
var qmpClassic = {
 id:"qmp-classic",version:1,window:{width:350,height:231},
 background:"qrc:/assets/skins/qmp-classic/body.png",mask:"qrc:/assets/skins/qmp-classic/body.png",
 dragRegions:[{x:0,y:0,w:220,h:29}],
 buttons:[
  {id:"skinPlay",action:"playPause",label:"Reproduzir",x:12,y:167,w:46,h:46,shape:"ellipse",playingOverlay:true},
  {id:"skinStop",action:"stop",label:"Parar",x:63,y:170,w:33,h:33,shape:"ellipse"},
  {id:"skinPrevious",action:"previous",label:"Anterior",x:104,y:170,w:33,h:33,shape:"ellipse"},
  {id:"skinNext",action:"next",label:"Próxima",x:145,y:170,w:33,h:33,shape:"ellipse"},
  {id:"skinImport",action:"import",label:"Adicionar músicas",x:203,y:170,w:33,h:33,shape:"ellipse"},
  {id:"skinSettings",action:"settings",label:"Preferências",x:288,y:158,w:14,h:15,shape:"ellipse"},
  {id:"skinLibrary",action:"library",label:"Biblioteca e playlists",x:316,y:158,w:14,h:15,shape:"ellipse"},
  {id:"skinLyrics",action:"lyrics",label:"Letras",x:269,y:205,w:17,h:18,shape:"ellipse"},
  {id:"skinEqualizer",action:"eq",label:"Equalizador",x:297,y:205,w:20,h:18,shape:"ellipse"},
  {id:"skinVisualization",action:"visualization",label:"Visualização",x:36,y:135,w:18,h:13,shape:"rect"},
  {id:"skinShuffle",action:"shuffle",label:"Shuffle",x:58,y:135,w:18,h:13,shape:"rect"},
  {id:"skinRepeat",action:"repeat",label:"Repetir",x:82,y:135,w:18,h:13,shape:"rect"},
  {id:"skinModernButton",action:"modern",label:"Interface Sonar",x:251,y:3,w:17,h:18,shape:"rect"},
  {id:"skinMinimize",action:"minimize",label:"Minimizar",x:302,y:3,w:17,h:18,shape:"rect"},
  {id:"skinClose",action:"close",label:"Fechar",x:323,y:3,w:17,h:18,shape:"ellipse"}
 ],
 sliders:[
  {id:"skinSeek",action:"seek",label:"Posição da música",x:106,y:131,w:229,h:20,handleWidth:5,handleHeight:6,color:"#b4ff93"},
  {id:"skinVolume",action:"volume",label:"Volume",x:262,y:179,w:60,h:20,handleWidth:4,handleHeight:9,color:"#348b20"}
 ],
 texts:[
  {id:"skinTrackTitle",field:"title",x:96,y:63,w:234,h:22,size:14,bold:true,color:"#e6ffe0"},
  {id:"skinTrackArtist",field:"artist",x:96,y:86,w:234,h:18,size:11,color:"#c3dfb9"},
  {id:"skinTime",field:"time",x:274,y:109,w:58,h:18,size:11,alignRight:true,color:"#e6ffe0"}
 ],
 spectrum:{x:101,y:109,w:170,h:19,color:"#72dc4b"}
}
