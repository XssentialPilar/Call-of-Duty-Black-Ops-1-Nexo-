// All coordinates are local to a single camera. A velocity is a signed
// half-exposure in pixels. No previous color buffer is sampled.
float4 size : register(c0);          // reciprocal dimensions, dimensions
float4 shutter : register(c1);       // K, half exposure, near scale, sRGB
float4 tiles : register(c2);         // inverse counts, counts
float4 depthUV : register(c3);       // scale and offset into shared FloatZ
float4 projection : register(c4);    // P22, P32, hacked P32, hardware depth
float4 noise : register(c5);         // phase, near cutoff, jitter xy in NDC
row_major float4x4 reproj : register(c6);
row_major float4x4 current : register(c10);
row_major float4x4 previous : register(c14);
sampler2D s0 : register(s0);
sampler2D s1 : register(s1);
sampler2D s2 : register(s2);
sampler2D zSampler : register(s3);
float raw(float2 uv){
    return tex2Dlod(zSampler,float4(saturate(uv)*depthUV.xy+depthUV.zw,0,0)).r;
}
float unpackZ(float z){
    // BO1's R32F prepass writes view-space distance in game units.
    // The clear value 1.0 represents uncovered sky. INTZ stores hardware Z.
    if(projection.w<0.5)return z<=1.?projection.x:saturate(projection.x+projection.y/z);
    return saturate((z-0.015625)*(64./63.));
}
float viewZ(float2 uv){
    float z=raw(uv);
    if(projection.w<0.5)return z<0.?abs(z):(z<=1.?1.e6:z);
    if(z<0.015625)
        return min(noise.y,abs(projection.z)/max(1.e-5,projection.x-z*64.));
    return abs(projection.y)/max(1.e-5,projection.x-unpackZ(z));
}
float2 cap(float2 v,float scale){
    float2 motion=v*float2(0.5,-0.5)*size.zw*shutter.y*scale;
    float d2=dot(motion,motion);
    if(!(d2>=.0625 && d2<1.e16))return 0;
    return motion*min(1.,shutter.x*rsqrt(d2));
}
struct Quad { float4 pos:POSITION; float2 uv:TEXCOORD0; };
Quad fullscreen(float3 pos:POSITION,float2 uv:TEXCOORD0){
    Quad o;o.pos=float4(pos,1);o.uv=uv;return o;
}
float4 velocity(float2 uv:TEXCOORD0):COLOR0 {
    float z=raw(uv);
    bool nearGun=projection.w>0.5 ? z<0.015625 : z<0.;
    float2 xy=uv*float2(2,-2)+float2(-1,1)-noise.zw;
    float depth=unpackZ(z);
    nearGun=nearGun||abs(projection.y)<noise.y*(projection.x-depth);
    // A camera rotation acts on a direction, not the very short compressed
    // weapon depth. Negative FloatZ values identify the weapon pass.
    float4 old=mul(float4(xy,nearGun?projection.x:depth,1),reproj);
    if(old.w<=0.00001)return 0;
    return float4(cap(xy-old.xy/old.w,nearGun?shutter.z:1),0,1);
}
struct ObjectV {float4 pos:POSITION; float4 clean:TEXCOORD0; float4 last:TEXCOORD1;};
ObjectV pose(float3 p:POSITION,float3 prev:TEXCOORD0){
    ObjectV v;
    v.clean=mul(float4(p,1),current);
    v.last=mul(float4(prev,1),previous);
    v.pos=v.clean;v.pos.xy+=noise.zw*v.pos.w;
    return v;
}
float4 objectVelocity(float4 here:TEXCOORD0,float4 last:TEXCOORD1):COLOR0 {
    clip(min(here.w,last.w)-.0001);
    float3 ndc=here.xyz/here.w;
    float2 uv=(ndc.xy+noise.zw)*float2(.5,-.5)+.5;
    float z=raw(uv);
    // Match the visible surface against resolved Z, never modify game Z.
    float diff=abs(unpackZ(z)-ndc.z);
    clip(0.000002+0.001*abs(projection.y)/here.w-diff);
    if(projection.w>.5)clip(z-.015625);
    else clip(.05+.001*here.w-abs(z-here.w));
    return float4(cap(ndc.xy-last.xy/last.w,1),0,1);
}
float2 larger(float2 a,float2 b){return dot(b,b)>dot(a,a)?b:a;}
float4 tileX(float2 uv:TEXCOORD0):COLOR0 {
    float2 m=0;
    float base=floor(uv.x*tiles.z)*shutter.x;
    [loop] for(int i=0;i<(int)shutter.x;++i)
        m=larger(m,tex2Dlod(s0,float4((base+i+.5)*size.x,uv.y,0,0)).xy);
    return float4(m,0,1);
}
float4 tileY(float2 uv:TEXCOORD0):COLOR0 {
    float2 m=0;
    float base=floor(uv.y*tiles.w)*shutter.x;
    [loop] for(int i=0;i<(int)shutter.x;++i)
        m=larger(m,tex2Dlod(s0,float4(uv.x,(base+i+.5)*size.y,0,0)).xy);
    return float4(m,0,1);
}
float4 neighbor(float2 uv:TEXCOORD0):COLOR0 {
    float2 m=tex2D(s0,uv).rg;
    [unroll]for(int y=-1;y<=1;y++) [unroll]for(int x=-1;x<=1;x++){
        float2 dir=float2(x,y);
        float2 v=tex2D(s0,uv+dir*tiles.xy).xy;
        // Centered shutters traverse both signs. Diagonal tiles only reach
        // the center if both velocity components cross the shared corner.
        if(x*y==0 || (v.x*x)*(v.y*y)>0)m=larger(m,v);
    }
    return float4(m,0,1);
}
float3 decode(float3 c){
    if(shutter.w<.5)return c;
    return lerp(c/12.92,pow(max(0,(c+.055)/1.055),2.4),step(.04045,c));
}
float3 encode(float3 c){
    if(shutter.w<.5)return c;
    c=saturate(c);
    return lerp(12.92*c,1.055*pow(c,1./2.4)-.055,step(.0031308,c));
}
float ign(float2 pixel){
    return frac(52.9829189*frac(dot(pixel,float2(.06711056,.00583715))));
}
#ifndef TAPS
#define TAPS 12
#endif
float4 reconstruct(float2 uv:TEXCOORD0):COLOR0{
    float4 center=tex2D(s0,uv);
    float2 self=tex2D(s1,uv).xy;
    float2 tile=(floor(uv*size.zw/shutter.x)+.5)*tiles.xy;
    float2 dominant=tex2D(s2,tile).xy;
    if(dot(dominant,dominant)<.0625)return center;
    float z0=viewZ(uv);
    float speed=length(self);
    float jitter=ign(floor(uv*size.zw)+noise.x);
    float sum=1./max(1.,speed);
    float3 color=decode(center.rgb)*sum;
    [loop]for(int j=0;j<TAPS;j++){
        float t=((j+.15+.7*jitter)*(2./TAPS))-1.;
        float2 axis=(frac(j*.5)>.25 && speed>.5)?self:dominant;
        float2 delta=axis*t;
        float2 p=uv+delta*size.xy;
        float2 edge=min(p,1-p);
        if(min(edge.x,edge.y)<=0.)continue;
        float zs=viewZ(p);
        float2 other=tex2Dlod(s1,float4(p,0,0)).xy;
        float dist=max(.01,length(delta));
        float2 dir=delta/dist;
        float reach0=abs(dot(self,dir)),reach1=abs(dot(other,dir));
        float dz=(zs-z0)/max(.25,.02*min(z0,zs));
        float fg=saturate(1.-dz), bg=saturate(1.+dz);
        float a=fg*saturate(1.-dist/max(.01,reach1));
        float b=bg*saturate(1.-dist/max(.01,reach0));
        float both=saturate(min(reach0,reach1)-dist+.5);
        float w=(a+b+2.*both)*saturate(1.-abs(t)*.45);
        color+=decode(tex2Dlod(s0,float4(p,0,0)).rgb)*w;
        sum+=w;
    }
    return float4(encode(color/sum),center.a);
}
