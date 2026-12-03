// Copyright (c) Wojciech Figat. All rights reserved.
// Independent realtime implementations of Blender material utility operations.
#ifndef FLAX_BLENDER_UTILITY
#define FLAX_BLENDER_UTILITY
#include "./Flax/Math/BlenderNoise.hlsl"
#include "./Flax/Math/BlenderNoise4D.hlsl"

float BU_Div(float a,float b) { return b!=0?a/b:0; }
float3 BU_Div(float3 a,float3 b) { return float3(BU_Div(a.x,b.x),BU_Div(a.y,b.y),BU_Div(a.z,b.z)); }
float BU_Wrap(float x,float low,float high) { float d=high-low;return d!=0?x-d*floor((x-low)/d):low; }
float3 BU_Wrap(float3 x,float3 low,float3 high) {return float3(BU_Wrap(x.x,low.x,high.x),BU_Wrap(x.y,low.y,high.y),BU_Wrap(x.z,low.z,high.z));}
float3 BU_Normalize(float3 v) {float l=dot(v,v);return l>0?v*rsqrt(l):0;}
float BU_SmoothMin(float a,float b,float k) {if(k==0)return min(a,b);float h=max(k-abs(a-b),0)/k;return min(a,b)-h*h*h*k/6;}
float BU_Math(int op,float a,float b,float c)
{
    switch(op)
    {
    case 0:return a+b; case 1:return a-b; case 2:return a*b; case 3:return BU_Div(a,b);
    case 4:return a*b+c;
    case 5:return a>=0?pow(a,b):(b==floor(b)?pow(-a,b)*(fmod(abs(b),2)==0?1:-1):0);
    case 6:return a>0&&b>0&&b!=1?log(a)/log(b):0;
    case 7:return sqrt(max(a,0));case 8:return a>0?rsqrt(a):0;case 9:return abs(a);case 10:return exp(a);
    case 11:return min(a,b);case 12:return max(a,b);case 13:return a<b;case 14:return a>b;
    case 15:return sign(a);case 16:return a==b||abs(a-b)<=max(c,1.192092896e-7);
    case 17:return BU_SmoothMin(a,b,c);case 18:return -BU_SmoothMin(-a,-b,c);
    case 19:return floor(a+.5);case 20:return floor(a);case 21:return ceil(a);case 22:return trunc(a);case 23:return frac(a);
    case 24:return b!=0?fmod(a,b):0;case 25:return b!=0?a-b*floor(a/b):0;
    case 26:return BU_Wrap(a,c,b);case 27:return b!=0?floor(a/b)*b:0;
    case 28:return b!=0?abs(BU_Wrap(a-b,0,2*b)-b):0;
    case 29:return sin(a);case 30:return cos(a);case 31:return tan(a);
    case 32:return asin(clamp(a,-1,1));case 33:return acos(clamp(a,-1,1));case 34:return atan(a);case 35:return atan2(a,b);
    case 36:return sinh(a);case 37:return cosh(a);case 38:return tanh(a);case 39:return radians(a);case 40:return degrees(a);
    }
    return 0;
}
float3 BU_VectorMath(int op,float3 a,float3 b,float3 c,float scale)
{
    switch(op)
    {
    case 0:return a+b;case 1:return a-b;case 2:return a*b;case 3:return BU_Div(a,b);case 4:return a*b+c;
    case 5:return cross(a,b);case 6:return b*BU_Div(dot(a,b),dot(b,b));case 7:return reflect(a,BU_Normalize(b));
    case 8:return refract(a,BU_Normalize(b),scale);case 9:return dot(c,b)<0?a:-a;
    case 10:return dot(a,b);case 11:return distance(a,b);case 12:return length(a);case 13:return a*scale;
    case 14:return BU_Normalize(a);case 15:return abs(a);case 16:return min(a,b);case 17:return max(a,b);
    case 18:return floor(a);case 19:return ceil(a);case 20:return frac(a);
    case 21:return float3(b.x!=0?fmod(a.x,b.x):0,b.y!=0?fmod(a.y,b.y):0,b.z!=0?fmod(a.z,b.z):0);
    case 22:return BU_Wrap(a,c,b);case 23:return floor(BU_Div(a,b))*b;
    case 24:return sin(a);case 25:return cos(a);case 26:return tan(a);
    }
    return 0;
}
float BU_Map(float v,float f0,float f1,float t0,float t1,float steps,int interpolation,bool bounded)
{
    float t=BU_Div(v-f0,f1-f0);
    if(interpolation==1)t=steps>0?floor(t*(steps+1))/steps:0;
    if(interpolation>=2) {t=saturate(t);t=interpolation==2?t*t*(3-2*t):t*t*t*(t*(t*6-15)+10);}
    float result=lerp(t0,t1,t);
    return bounded?clamp(result,min(t0,t1),max(t0,t1)):result;
}
float3 BU_Map(float3 v,float3 f0,float3 f1,float3 t0,float3 t1,float3 steps,int interpolation,bool bounded)
{
    return float3(BU_Map(v.x,f0.x,f1.x,t0.x,t1.x,steps.x,interpolation,bounded),BU_Map(v.y,f0.y,f1.y,t0.y,t1.y,steps.y,interpolation,bounded),BU_Map(v.z,f0.z,f1.z,t0.z,t1.z,steps.z,interpolation,bounded));
}
float3 BU_RGBToHSV(float3 c)
{
    float hi=max(c.r,max(c.g,c.b)),lo=min(c.r,min(c.g,c.b)),d=hi-lo,h=0;
    if(d!=0) {h=hi==c.r?(c.g-c.b)/d:hi==c.g?2+(c.b-c.r)/d:4+(c.r-c.g)/d;h=frac(h/6);}
    return float3(h,hi!=0?d/hi:0,hi);
}
float3 BU_HSVToRGB(float3 c)
{
    float3 hue=saturate(abs(frac(c.xxx+float3(0,2.0/3,1.0/3))*6-3)-1);
    return c.z*lerp(1,hue,c.y);
}
float3 BU_RGBToHSL(float3 c)
{
    float3 hsv=BU_RGBToHSV(c);float hi=max(c.r,max(c.g,c.b)),lo=min(c.r,min(c.g,c.b)),l=(hi+lo)*.5;
    return float3(hsv.x,hi==lo?0:BU_Div(hi-lo,1-abs(2*l-1)),l);
}
float3 BU_HSLToRGB(float3 c)
{
    float3 hue=saturate(abs(frac(c.xxx+float3(0,2.0/3,1.0/3))*6-3)-1);
    return c.z+(hue-.5)*(1-abs(2*c.z-1))*c.y;
}
float3 BU_CombineColor(float3 c,int mode) {return mode==1?BU_HSVToRGB(c):mode==2?BU_HSLToRGB(c):c;}
float3 BU_SeparateColor(float3 c,int mode) {return mode==1?BU_RGBToHSV(c):mode==2?BU_RGBToHSL(c):c;}
float4 BU_Ramp(float4 previous,float4 a,float4 b,float4 following,float t,int interpolation,int mode,int hueDirection)
{
    if(interpolation==1)return a;
    if(interpolation==2)t=t*t*(3-2*t);
    if(mode!=0)
    {
        float3 x=BU_SeparateColor(a.rgb,mode),y=BU_SeparateColor(b.rgb,mode);float d=y.x-x.x;
        if(hueDirection==0)d=d>.5?d-1:d<-.5?d+1:d;
        if(hueDirection==1)d=d>=0?(d<.5?d-1:d):(d>-.5?d+1:d);
        if(hueDirection==2&&d>0)d-=1;if(hueDirection==3&&d<0)d+=1;
        float3 mixed=lerp(x,y,t);mixed.x=frac(x.x+d*t);return float4(BU_CombineColor(mixed,mode),lerp(a.a,b.a,t));
    }
    if(interpolation==3)return .5*((2*a)+(-previous+b)*t+(2*previous-5*a+4*b-following)*t*t+(-previous+3*a-3*b+following)*t*t*t);
    if(interpolation==4)return (previous*pow(1-t,3)+a*(3*t*t*t-6*t*t+4)+b*(-3*t*t*t+3*t*t+3*t+1)+following*t*t*t)/6;
    return lerp(a,b,t);
}
float BU_Bezier(float x,float2 a,float2 ha,float2 hb,float2 b)
{
    float low=0,high=1;
    [unroll]for(int i=0;i<18;i++) {float t=(low+high)*.5,s=1-t;float bx=s*s*s*a.x+3*s*s*t*ha.x+3*s*t*t*hb.x+t*t*t*b.x;if(bx<x)low=t;else high=t;}
    float t=(low+high)*.5,s=1-t;return s*s*s*a.y+3*s*s*t*ha.y+3*s*t*t*hb.y+t*t*t*b.y;
}
float4 BU_BrightContrast(float4 c,float bright,float contrast)
{
    return float4(max((1+contrast)*c.rgb+bright-contrast*.5,0),c.a);
}
float4 BU_Gamma(float4 c,float gamma)
{
    if(gamma==0)return float4(1,1,1,c.a);
    return float4(c.r>0?pow(c.r,gamma):c.r,c.g>0?pow(c.g,gamma):c.g,c.b>0?pow(c.b,gamma):c.b,c.a);
}
float4 BU_Hue(float4 c,float hue,float saturation,float value,float fac)
{
    float3 hsv=BU_RGBToHSV(c.rgb);hsv.x=frac(hsv.x+hue+.5);hsv.y=saturate(hsv.y*saturation);hsv.z*=value;
    return float4(lerp(c.rgb,BU_HSVToRGB(hsv),fac),c.a);
}
#include "./Flax/Math/BlenderMix.hlsl"

float3 BU_RotateAxis(float3 v,float3 axis,float angle)
{
    axis=BU_Normalize(axis);float s=sin(angle),c=cos(angle);return v*c+cross(axis,v)*s+axis*dot(axis,v)*(1-c);
}
float3 BU_RotateEuler(float3 v,float3 angles,bool inverseRotation)
{
    if(inverseRotation) {v=BU_RotateAxis(v,float3(0,0,1),-angles.z);v=BU_RotateAxis(v,float3(0,1,0),-angles.y);return BU_RotateAxis(v,float3(1,0,0),-angles.x);}
    v=BU_RotateAxis(v,float3(1,0,0),angles.x);v=BU_RotateAxis(v,float3(0,1,0),angles.y);return BU_RotateAxis(v,float3(0,0,1),angles.z);
}
float3 BU_Mapping(float3 v,float3 location,float3 rotation,float3 scale,int mode)
{
    if(mode==1)return BU_Div(BU_RotateEuler(v-location,rotation,true),scale);
    if(mode==3)return BU_Normalize(BU_RotateEuler(BU_Div(v,scale),rotation,false));
    return BU_RotateEuler(v*scale,rotation,false)+(mode==0?location:0);
}
float3 BU_Rotate(float3 v,float3 center,float3 axis,float angle,float3 rotation,int mode,bool inverted)
{
    if(mode==4)return center+BU_RotateEuler(v-center,rotation,inverted);
    if(mode==1)axis=float3(1,0,0);if(mode==2)axis=float3(0,1,0);if(mode==3)axis=float3(0,0,1);
    return center+BU_RotateAxis(v-center,axis,inverted?-angle:angle);
}
float4 BU_EulerQuaternion(float3 r)
{
    float3 c=cos(r*.5),s=sin(r*.5);
    return float4(s.x*c.y*c.z-c.x*s.y*s.z,c.x*s.y*c.z+s.x*c.y*s.z,c.x*c.y*s.z-s.x*s.y*c.z,c.x*c.y*c.z+s.x*s.y*s.z);
}
float3 BU_RotateMix(float3 a,float3 b,float f)
{
    float4 qa=BU_EulerQuaternion(a),qb=BU_EulerQuaternion(b);float d=dot(qa,qb);if(d<0){qb=-qb;d=-d;}
    float4 q;
    if(d>.9995)q=normalize(lerp(qa,qb,f));else {float angle=acos(clamp(d,-1,1));q=(qa*sin((1-f)*angle)+qb*sin(f*angle))/sin(angle);}
    return float3(atan2(2*(q.w*q.x+q.y*q.z),1-2*(q.x*q.x+q.y*q.y)),asin(clamp(2*(q.w*q.y-q.z*q.x),-1,1)),atan2(2*(q.w*q.z+q.x*q.y),1-2*(q.y*q.y+q.z*q.z)));
}
// An actual inverse, including nonuniform scale and shear. The old local-space
// utility used a transpose and is retained only for compatibility graphs.
float3x3 BU_Inverse(float3x3 m)
{
    float3 a=cross(m[1],m[2]),b=cross(m[2],m[0]),c=cross(m[0],m[1]);float d=dot(m[0],a);
    return abs(d)>1e-20?transpose(float3x3(a,b,c))/d:(float3x3)0;
}
float3 BU_Transform(float3 v,int kind,int from,int to,float4x4 objectMatrix,float4x4 viewMatrix)
{
    if(from==to)return v;
    float3x3 obj=(float3x3)objectMatrix,view=(float3x3)viewMatrix;
    float3x3 sourceBasis=from==1?obj:from==2?BU_Inverse(view):(float3x3)float3x3(1,0,0,0,1,0,0,0,1);
    float3 origin=from==1?objectMatrix[3].xyz:from==2?mul(-viewMatrix[3].xyz,BU_Inverse(view)):0;
    float3x3 inverseTo=to==1?BU_Inverse(obj):to==2?view:(float3x3)float3x3(1,0,0,0,1,0,0,0,1);
    float3 toOrigin=to==1?objectMatrix[3].xyz:to==2?mul(-viewMatrix[3].xyz,BU_Inverse(view)):0;
    float3x3 transform=mul(sourceBasis,inverseTo);
    if(kind==2)return BU_Normalize(mul(v,transpose(BU_Inverse(transform))));
    return mul(v,transform)+(kind==0?mul(origin-toOrigin,inverseTo):0);
}
float BU_Fresnel(float eta,float cosTheta)
{
    eta=max(eta,1e-5);cosTheta=abs(cosTheta);float sin2=(1-cosTheta*cosTheta)/(eta*eta);
    if(sin2>=1)return 1;float t=sqrt(max(1-sin2,0));
    float rs=BU_Div(cosTheta-eta*t,cosTheta+eta*t),rp=BU_Div(eta*cosTheta-t,eta*cosTheta+t);
    return (rs*rs+rp*rp)*.5;
}
float BU_Facing(float blend,float cosTheta)
{
    blend=clamp(blend,0,.99999);float power=blend<.5?2*blend:.5/(1-blend);
    return 1-pow(abs(cosTheta),power);
}
float3 BU_Bump(float height,float distance,float strength,float3 normal,float3 pos,bool inverted)
{
    float3 dx=ddx(pos),dy=ddy(pos),rx=cross(dy,normal),ry=cross(normal,dx);
    float det=dot(dx,rx);float3 gradient=rx*ddx(height)+ry*ddy(height);
    float3 bumped=BU_Normalize(abs(det)*normal-sign(det)*gradient*distance*(inverted?-1:1));
    return BU_Normalize(lerp(normal,bumped,saturate(strength)));
}
float3 BU_ApplyNormalMap(float strength,float4 color,int space,float3x3 tbn,float3x3 objectMatrix)
{
    float3 n=color.rgb*2-1;n.xy*=strength;n.z=lerp(1,n.z,saturate(strength));
    if(space==0)return BU_Normalize(mul(n,tbn));
    if(space==1||space==3)return BU_Normalize(mul(n,transpose(BU_Inverse(objectMatrix))));
    return BU_Normalize(n);
}
float3 BU_Displace(float height,float3 normal,int space,float3x3 objectMatrix)
{
    if(space==1)return normal*height;
    float3 localNormal=BU_Normalize(mul(normal,transpose(objectMatrix)));
    return mul(localNormal*height,objectMatrix);
}
float3 BU_VectorDisplace(float4 v,float mid,float scale,int space,float3x3 tbn,float3x3 objectMatrix)
{
    float3 d=(v.rgb-mid)*scale;return space==0?mul(d,tbn):space==1?mul(d,objectMatrix):d;
}
float BU_Checker(float3 p,float scale)
{
    // A small nudge prevents floor precision from changing planar cells at integers.
    int3 cell=(int3)floor((p+1e-6)*scale);return (cell.x+cell.y+cell.z)&1;
}
float BU_Gradient(float3 p,int mode)
{
    if(mode==1)return max(p.x,0)*max(p.x,0);if(mode==2)return smoothstep(0,1,p.x);
    if(mode==3)return (p.x+p.y)*.5;if(mode==6)return atan2(p.y,p.x)/6.28318530718+.5;
    if(mode==4||mode==5){float v=max(1-length(p),0);return mode==5?v*v:v;}return p.x;
}
uint BU_Hash4(uint4 v)
{
    return BlenderNoiseHash(v.x,v.y,v.z,v.w);
}
#include "./Flax/Math/BlenderProcedural.hlsl"
float BU_White(float3 p,float w,int dimensions)
{
    uint h=dimensions==0?BlenderNoiseHash(asuint(w)):dimensions==1?BlenderNoiseHash(asuint(p.x),asuint(p.y)):dimensions==2?BlenderNoiseHash(asuint(p.x),asuint(p.y),asuint(p.z)):BU_Hash4(asuint(float4(p,w)));
    return (float)h/4294967295.0;
}
float3 BU_WhiteColor(float3 p,float w,int dimensions)
{
    return dimensions==0?hash_float_to_float3(w):dimensions==1?hash_float2_to_float3(p.xy):dimensions==2?hash_float3_to_float3(p):hash_float4_to_float3(float4(p,w));
}
float BU_Wave(float3 p,float scale,float distortion,float detail,float detailScale,float roughness,float phase,int type,int bands,int rings,int profile)
{
    p=(p*scale+1e-6)*.999999;float n=type==0?(bands==3?(p.x+p.y+p.z)*10:p[bands]*20):(rings==3?length(p):length(rings==0?p.yz:rings==1?p.xz:p.xy))*20;
    if(distortion!=0)n+=distortion*(BlenderNoiseTexture(p*detailScale,1,detail,roughness,2,0,0,1,0,true,false).a*2-1);
    n+=phase;if(profile==1)return frac(n/6.28318530718);if(profile==2)return abs(n/6.28318530718-floor(n/6.28318530718+.5))*2;return .5-.5*cos(n);
}
float4 BU_Noise(float3 p,float w,float scale,float detail,float roughness,float lacunarity,float offset,float gain,float distortion,int dims,int type,bool normalized,bool colorNeeded)
{
    int mapping[5]={1,4,3,0,2};type=mapping[clamp(type,0,4)];
    if(dims==0)return BlenderNoiseTexture(w,scale,detail,roughness,lacunarity,distortion,offset,gain,type,normalized,colorNeeded);
    if(dims==1)return BlenderNoiseTexture(p.xy,scale,detail,roughness,lacunarity,distortion,offset,gain,type,normalized,colorNeeded);
    if(dims==2)return BlenderNoiseTexture(p,scale,detail,roughness,lacunarity,distortion,offset,gain,type,normalized,colorNeeded);
    return BlenderNoiseTexture(float4(p,w),scale,detail,roughness,lacunarity,distortion,offset,gain,type,normalized,colorNeeded);
}
#endif
