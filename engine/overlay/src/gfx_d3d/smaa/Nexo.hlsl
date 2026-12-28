// Shader Model 3. Positions arrive at pixel centers (XYZRHW).
float4 metrics : register(c0);
float4 subsample : register(c1);
float4 settings : register(c2); // valid history, sharpening, spatial pair
float4 rayU : register(c3);
float4 rayV : register(c4);
float4 rayW : register(c5);
sampler2D image : register(s0);
sampler2D aux : register(s1);
sampler2D search : register(s2);
#define SMAA_RT_METRICS metrics
#define SMAA_HLSL_3
#define SMAA_PRESET_ULTRA
#include "SMAA.hlsl"

float4 Detect(float2 uv:TEXCOORD0) : COLOR0 {
    float4 d[3];
    SMAAEdgeDetectionVS(uv,d);
    // Color contrast catches colored silhouettes at similar luminance.
    // On an already spatially resolved pair only treat residual hard edges.
    float2 edges=SMAAColorEdgeDetectionPS(uv,d,image);
    float3 c=tex2Dlod(image,float4(uv,0,0)).rgb;
    float3 x=abs(c-tex2Dlod(image,float4(d[0].xy,0,0)).rgb);
    float3 y=abs(c-tex2Dlod(image,float4(d[0].zw,0,0)).rgb);
    return float4(edges*step(0.15*settings.w,float2(max(x.r,max(x.g,x.b)),max(y.r,max(y.g,y.b)))),0,0);
}
float4 Weights(float2 uv:TEXCOORD0) : COLOR0 {
    float2 px; float4 d[3];
    SMAABlendingWeightCalculationVS(uv,px,d);
    return SMAABlendingWeightCalculationPS(uv,px,d,image,aux,search,subsample);
}
float4 Blend(float2 uv:TEXCOORD0) : COLOR0 {
    float4 d;
    SMAANeighborhoodBlendingVS(uv,d);
    float4 color=SMAANeighborhoodBlendingPS(uv,d,image,aux);
    if(settings.z>0.5) color=0.5*(color+tex2Dlod(search,float4(uv,0,0)));
    return color;
}
// Reproject camera rotation and zoom, reject offscreen history and clamp
// against the current neighborhood. DX9 has no per-object motion here.
// History is
// the previous unsharpened *sample*, never the accumulated output.
float4 Finish(float2 uv:TEXCOORD0) : COLOR0 {
    float4 c=tex2D(image,uv);
    if(settings.x+settings.y==0) return c;
    float2 dx=float2(metrics.x,0), dy=float2(0,metrics.y);
    float3 n=tex2D(image,uv-dy).rgb, s=tex2D(image,uv+dy).rgb;
    float3 w=tex2D(image,uv-dx).rgb, e=tex2D(image,uv+dx).rgb;
    float3 lo=min(c.rgb,min(min(n,s),min(w,e)));
    float3 hi=max(c.rgb,max(max(n,s),max(w,e)));
    float3 ray=float3(uv,1);
    float z=dot(ray,rayW.xyz);
    float2 prev=float2(dot(ray,rayU.xyz),dot(ray,rayV.xyz))/max(z,0.001);
    float visible=step(0.001,z)*step(max(abs(prev.x-0.5),abs(prev.y-0.5)),0.5);
    float3 old=tex2D(aux,prev).rgb;
    float3 clipped=clamp(old,lo,hi);
    float3 delta=abs(old-clipped);
    float disagreement=dot(abs(old-c.rgb),float3(0.299,0.587,0.114));
    float weight=0.5*settings.x*visible*saturate(1.0-6.0*max(delta.r,max(delta.g,delta.b)));
    weight*=1.0-0.85*smoothstep(0.18,0.75,disagreement);
    float3 resolved=lerp(c.rgb,clipped,weight);
    // Avoid reintroducing stairsteps where temporal samples disagree.
    float3 sharp=(c.rgb-0.25*(n+s+w+e))*settings.y*(1.0-smoothstep(0.025,0.18,disagreement));
    return float4(clamp(resolved+sharp,lo,hi),c.a);
}
