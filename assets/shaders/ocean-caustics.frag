#version 440
layout(location=0) in vec2 qt_TexCoord0;
layout(location=0) out vec4 fragColor;
layout(std140,binding=0) uniform buf {
 mat4 qt_Matrix;
 float qt_Opacity;
 float phase;
 float deep;
 vec2 viewportSize;
 vec2 imageOffset;
 vec2 imageExtent;
 vec4 tint;
};
void main(){
 vec2 uv=(qt_TexCoord0*viewportSize-imageOffset)/imageExtent;
 float alpha=0.0;
 vec3 color=mix(vec3(1.0),tint.rgb,.4);
 if(deep>.5){
  vec2 d=uv-vec2(.90,.10);
  float glow=exp(-dot(d*vec2(5.0,7.0),d*vec2(5.0,7.0)));
  alpha=glow*(.075+.065*sin(phase*2.0+uv.y*8.0));
  color=mix(vec3(.48,.32,1.0),tint.rgb,.35);
 }else{
  for(int i=0;i<5;i++){
   float n=float(i);
   float origin=.025+n*.022+.009*sin(phase+n*1.7);
   float slope=.16+n*.09+.035*sin(phase+n*.9);
   float center=origin+uv.y*slope;
   float spread=.006+.026*max(0.0,uv.y);
   float beam=exp(-pow((uv.x-center)/spread,2.0));
   alpha+=beam*.105*exp(-uv.y*1.3)*(.8+.2*sin(phase+n));
  }
  vec2 p=uv*vec2(21.0,17.0);
  p+=vec2(sin(p.y*.72+phase),cos(p.x*.63-phase))*.7;
  float web=sin(p.x+sin(p.y)*.8+phase)*sin(p.y+sin(p.x*.8-phase)*.8-phase);
  float caustic=pow(clamp(1.0-abs(web),0.0,1.0),18.0);
  float floorMask=smoothstep(.38,.95,uv.y);
  alpha+=caustic*floorMask*.14;
  alpha=clamp(alpha,0.0,.32);
 }
 fragColor=vec4(color*alpha,alpha)*qt_Opacity;
}
