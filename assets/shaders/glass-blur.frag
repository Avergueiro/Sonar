#version 440
layout(location=0) in vec2 qt_TexCoord0;
layout(location=0) out vec4 fragColor;
layout(std140,binding=0) uniform buf {mat4 qt_Matrix;float qt_Opacity;vec2 texel;};
layout(binding=1) uniform sampler2D source;
void main(){
 vec2 p=qt_TexCoord0,d=texel*3.0;
 vec4 c=texture(source,p)*.20;
 c+=(texture(source,p+vec2(d.x,0))+texture(source,p-vec2(d.x,0))+texture(source,p+vec2(0,d.y))+texture(source,p-vec2(0,d.y)))*.12;
 c+=(texture(source,p+d)+texture(source,p-d)+texture(source,p+vec2(d.x,-d.y))+texture(source,p+vec2(-d.x,d.y)))*.08;
 fragColor=c*qt_Opacity;
}
