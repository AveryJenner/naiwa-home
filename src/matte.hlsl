// Matte sRGB base colour. All lighting and occlusion are evaluated in linear space.
Texture2D<float4> atlas : register(t0);
Texture2D<float> depthMap : register(t1);
SamplerState linearClamp : register(s0);
SamplerComparisonState pcf : register(s1);
struct In {float3 p:POSITION;float3 n:NORMAL;float2 uv:TEXCOORD0;float part:TEXCOORD1;};
struct Vary {float4 pos:SV_POSITION;float3 n:NORMAL;float2 uv:TEXCOORD0;float3 light:TEXCOORD1;float3 p:TEXCOORD2;nointerpolation float part:TEXCOORD3;};
static const float3 Sun=normalize(float3(-.32,.88,.48));
float3 shadowProj(float3 p){
  float3 a=normalize(cross(float3(0,1,0),Sun)),b=cross(Sun,a);
  p-=float3(0,278,0);
  return float3(dot(a,p)/480,dot(b,p)/480,.5-dot(Sun,p)/1140);
}
float4 lightVS(In v):SV_POSITION {return float4(shadowProj(v.p),1);}
Vary cameraVS(In v){
 Vary o;
 float3 x=float3(.78,0,.62578);
 float3 eye=float3(-.602,.272,.7506);
 float3 y=cross(eye,x);
 o.pos=float4((dot(x,v.p)+15)/420,(dot(y,v.p)-293)/420,.63-dot(eye,v.p)/1200,1);
 o.n=v.n;o.uv=v.uv;o.p=v.p;o.part=v.part;
 o.light=shadowProj(v.p+v.n*1.1);
 return o;
}
float4 shade(Vary a):SV_TARGET{
 float3 n=normalize(a.n);
 float2 uv=a.light.xy*float2(.5,-.5)+.5;
 float visibility=0;
 [unroll]for(int j=-1;j<=1;++j)[unroll]for(int i=-1;i<=1;++i)
 visibility+=depthMap.SampleCmpLevelZero(pcf,uv+float2(i,j)*.0022,a.light.z-.00145)/9;
 float3 albedo=atlas.SampleLevel(linearClamp,a.uv,0).rgb;
 // Matte burgundy lining in linear RGB. The lighting still follows cavity depth.
 if(a.part>=9){
   bool cheek=a.part>=11;
   float smile=a.part-(cheek?11:9);
   // Cheek wedges retain the skin color until their corner opens.
   float tint=cheek?smoothstep(.02,.46,smile):saturate(smile*4);
   albedo=lerp(albedo,float3(.095,.009,.019),tint);
 }
 float wrap=saturate(.34+.66*dot(n,Sun));
 float sky=saturate(.55+.45*n.y);
 float bounce=saturate(dot(n,normalize(float3(-.25,-.48,.65))));
 float3 diffuse=float3(.29,.165,.096)+sky*float3(.18,.27,.35)
             +float3(.89,.76,.63)*pow(wrap,1.6)*(.48+.52*visibility)
             +float3(.18,.124,.100)*bounce;
 float ao=lerp(.86,1,visibility);
 if(a.part==2||a.part==5)ao*=lerp(.73,1,smoothstep(219,260,a.p.y));
 float3 col=albedo*diffuse*ao;
 // Soft shoulder for yellow and ivory in direct light. No specular lobe.
 col=lerp(col,1-.12*exp(-(col-.88)/.12),step(.88,col));
 return float4(pow(saturate(col),1/2.2),1);
}