R"hlsl(
cbuffer World: register(b0) {
    row_major float4x4 vp;
    row_major float4x4 world;
    row_major float4x4 shadowVP;
    float4 eye;
    float4 sun;
    float4 back;
    float4 front;
    float4 rayX;
    float4 rayY;
    float4 rayZ;
};
Texture2D<float> depthTex : register(t0);
SamplerComparisonState cmp:register(s0);
struct Vertex { float3 pos:POSITION; float3 n:NORMAL; uint col:COLOR; uint material:TEXCOORD0; };
struct Pixel {float4 pos:SV_POSITION; float3 p:POSITION; float3 n:NORMAL; float3 albedo:COLOR; nointerpolation uint mat:TEXCOORD0;};
Pixel mainVS(Vertex v) {
    Pixel o;
    float4 p=mul(float4(v.pos,1),world);
    o.pos=mul(p,vp);
    o.p=p.xyz;
    o.n=mul(float4(v.n,0),world).xyz;
    o.albedo=float3(v.col>>16,(v.col>>8)&255,v.col&255)/255.;
    o.mat=v.material;
    return o;
}
float4 depthVS(Vertex v):SV_Position { return mul(mul(float4(v.pos,1),world),shadowVP); }
float hash(float2 p) {
    float3 q=frac(p.xyx*float3(.1031,.1030,.0973));
    q+=dot(q,q.yzx+33.33);
    return frac((q.x+q.y)*q.z);
}
float noise(float2 p) {
    float2 i=floor(p),u=frac(p);
    u=u*u*(3-2*u);
    return lerp(lerp(hash(i),hash(i+float2(1,0)),u.x),lerp(hash(i+float2(0,1)),hash(i+1),u.x),u.y);
}
float fbm(float2 p) {
    float sum=0;float a=.51;
    for(int i=0;i<5;i++){ sum+=a*noise(p);p=mul(p,float2x2(1.62,1.3,-1.3,1.62))+11.2;a*=.5; }
    return sum;
}
float3 sky(float3 dir) {
    float t=saturate(dir.z);
    float3 skyColor=lerp(float3(.81,.87,.94),float3(.102,.282,.515),pow(t,.51));
    float glow=saturate(dot(dir,sun.xyz));
    return skyColor+float3(1,.86,.63)*(.22*pow(glow,9)+2*pow(glow,360)+6*pow(glow,2400));
}
float3 finish(float3 col) {
    col=max(col,0);
    col=col*(1+col*.15)/(1+col*.92);
    return pow(saturate(col),.467);
}
struct Sky { float4 pos:SV_Position;float2 uv:TEXCOORD; };
Sky skyVS(uint i:SV_VertexID){
    Sky k; k.uv=float2((i<<1)&2,i&2)*2-1;
    k.pos=float4(k.uv,1,1);return k;
}
float4 skyPS(Sky k):SV_Target {
    float3 dir=normalize(rayZ.xyz+rayX.xyz*k.uv.x+rayY.xyz*k.uv.y);
    float2 p=dir.xy/(max(0.,dir.z)+.1);
    float n=fbm(p*.85+3.1);
    float3 c=sky(dir);
    c=lerp(c,lerp(float3(.72,.79,.87),float3(1.6,1.55,1.48),n),smoothstep(.42,.72,n)*.72);
    return float4(finish(c),1);
}
float visibility(float3 p,float3 n) {
    float3 s=mul(float4(p+n*.004,1),shadowVP).xyz;
    float2 uv=s.xy*float2(.5,-.5)+.5;
    float fade=smoothstep(.81,1,max(abs(s.x),abs(s.y)));
    if(fade>=1)return 1;
    float sum=0;
    [unroll] for(int i=-1;i<=1;i++) [unroll] for(int j=-1;j<=1;j++)
        sum+=depthTex.SampleCmpLevelZero(cmp,uv+float2(i,j)/2048.,s.z-.00014);
    return lerp(sum/9,1,fade);
}
float4 mainPS(Pixel f):SV_Target {
    float3 p=f.p,N=normalize(f.n),V=normalize(eye.xyz-p),L=sun.xyz;
    if(dot(V,N)<0) N=-N;
    float d=distance(eye.xyz,p);
    float3 albedo=f.albedo*f.albedo;
    uint m=f.mat;
    float ao=1;
    float rough=.64,metal=0;
    if(m==5||m==6){
        float2 uv=p.xy;
        float fine=noise(uv*190), grain=noise(uv*53);
        float broad=fbm(uv*.258);
        float cracks=noise(uv*.069+float2(0,noise(uv*.82)*.09)+.019*noise(uv*6));
        float seams=abs(frac(uv.x*.05882+.0015*(grain-.5))-.5);
        float wear=(.59+.47*broad+.23*noise(uv*2.7))*(.48+fine*.59+grain*.44);
        wear=lerp(wear,.74+broad*.48,smoothstep(3,19,d));
        wear*=1-.42*(1-smoothstep(.0001,.0017,seams))*(1-smoothstep(8,50,d));
        wear*=1-.48*(1-smoothstep(.0003,.0021,abs(cracks-.41)))*(1-smoothstep(3,23,d));
        float skid=abs(abs(uv.y+.52*sin(uv.x*.012))-.89);
        wear*=1-.2*(1-smoothstep(.01,.17,skid))*(.4+.6*grain);
        if(m==6)wear*=.54+.62*smoothstep(.19,.41,grain);
        albedo*=wear;
        N=normalize(N+float3(grain-.5,fine-.5,0)*(.22*(1-smoothstep(3,13,d))));
        float a=length(back.xy-p.xy),b=length(front.xy-p.xy);
        ao*=1-.43*exp(-1.3*(a+b-1.22))*saturate(1.3-back.z-front.z);
        ao*=1-.88*exp(-12*a-9*max(0.,back.z));
        ao*=1-.88*exp(-12*b-9*max(0.,front.z));
        rough=.84;
    } else if(m==1) {rough=.21;metal=.28;}
    else if(m==2 || m==14) {rough=m==2?.29:.132;metal=.86;}
    else if(m==3) {rough=.66;albedo*=.78+.48*noise(p.xy*310+p.z*121);}
    else if(m==4) {rough=.82;albedo*=.85+.31*noise(p.xy*420+p.z*300);}
    else if(m==7 || m==12){rough=.14;metal=.32;}
    else if(m==9){
        float u=p.x*.91+p.y*.78;
        float h=frac(p.z*.28);
        albedo*=.88+.12*sin(33*u);
        if(p.z>9&&h>.24&&h<.83&&frac(u*.5)<.76) albedo*=float3(.43,.58,.68);
    }else if(m==10) albedo*=.61+.56*noise(p.xy*16+p.z*14);
    else if(m==11){ rough=.36; }
    float light=visibility(p,N);
    float3 H=normalize(V+L);
    float NoL=saturate(dot(N,L)), NoV=saturate(dot(N,V));
    float NoH=saturate(dot(N,H)),VoH=saturate(dot(V,H));
    float3 F0=lerp(.038,albedo,metal);
    float a=rough*rough,k=(rough+1)*(rough+1)/8;
    float D=a*a/(3.141593*pow(NoH*NoH*(a*a-1)+1,2)+.000001);
    float G=1/(4*(NoV*(1-k)+k)*(NoL*(1-k)+k));
    float3 F=F0+(1-F0)*pow(1-VoH,5);
    float3 refl=reflect(-V,N);
    float3 env=lerp(float3(.094,.094,.1),sky(refl),smoothstep(-.16,.19,refl.z));
    float strip=smoothstep(.01,.08,refl.z)*(1-smoothstep(.13,.21,refl.z));
    env*=1-.66*strip*smoothstep(.45,.7,noise(refl.xy*10));
    float3 ref=(F0+(1-F0)*pow(1-NoV,5))*(1-rough)*env;
    float3 fill=lerp(float3(.18,.17,.16),float3(.49,.59,.76),saturate(N.z*.55+.46));
    float3 direct=(albedo*(1-metal*.86)+D*G*F*2.4)*float3(1.62,1.48,1.27)*NoL*light;
    float3 color=direct+(fill*albedo*(1-metal*.76)+ref)*ao;
    if(m==8)color+=albedo*1.9;
    float fog=1-exp(-max(0,d-14)*.00268);
    color=lerp(color,sky(-V),fog);
    return float4(finish(color),1);
}
)hlsl"
