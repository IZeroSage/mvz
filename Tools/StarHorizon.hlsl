// One angular sky painted in the original facing of the caster.
// The view under the horizon is its reflection, broken by moving waves.
float3 ray = normalize(-eye);
float2 ax = normalize(heading.xy);
float3 d = float3(dot(ray.xy,ax),dot(ray.xy,float2(-ax.y,ax.x)),ray.z);
float2 sea = d.xy / max(.023,abs(d.z));
float k = 1.-step(0.,d.z);
float time = max(0.,inst-1.65);
float openAmt = smoothstep(0.,.26,time);
float rush = exp(-1.85*time);
float travel = time*.17+(1.-rush)*.9;
float2 uvSea = float2(sea.x*.23+inst*.06,sea.y*.038);
float rip = Texture2DSample(atlas,atlasSampler,uvSea).g-.5;
rip += (Texture2DSample(atlas,atlasSampler,2.7*uvSea-0.18*inst).r-.5)*.49;
d.z = abs(d.z);
float distH = d.z;
d.z += k*smoothstep(.0,.11,d.z)*.105*rip;
d = normalize(d);
// The distant clouds rotate more slowly than the foreground star stream.
float2 pano = float2(atan2(d.y,d.x)*.4774648,asin(clamp(d.z,-1.,1.))*.83);
pano.x += travel*.064;
pano.y += sin(pano.x*4.18879+time*.93)*.056;
float3 a = Texture2DSample(atlas,atlasSampler,pano*float2(1.,1.6)+float2(.003*time,.132)).rgb;
float3 b = Texture2DSample(atlas,atlasSampler,pano*float2(2.,2.8)+float2(.251,-.005*time)).rgb;
float3 c = Texture2DSample(atlas,atlasSampler,pano*float2(4.,4.0)+float2(.25,.3)).rgb;

float tilt = .23+.026*sin(time*1.72);
float3 pole = float3(cos(tilt),0,sin(tilt));
float2 p = float2(d.y,d.z*pole.x-d.x*pole.z);
float r = max(.0001,length(d-pole));
float phi = atan2(p.y,p.x);
float rad = .161*(.84+.16*openAmt+.045*sin(3.2*time));
float lens = rad/r;
float angle = -.124+.154*sin(time*1.29);
float2 disc = float2(dot(p,float2(cos(angle),sin(angle))),dot(p,float2(-sin(angle),cos(angle))));
float blue = smoothstep(-.46,.63,d.y+.58*(a.r-.5));
float3 hue = lerp(float3(.45,.116,1.0),float3(.025,.655,1.0),blue);
float3 white = float3(.82,.94,1.);
float belt = abs(d.z-.27+d.y*.26+.3*(a.r-.5)+.095*(b.g-.5));
float fine = a.g*.56+b.r*.31+c.g*.13;
float haze = exp(-4.3*belt)*(1.-smoothstep(.4,.96,d.z));
float3 sky = float3(.002,.003,.014);
sky += hue*pow(saturate(fine*1.65-.36),3.7)*haze*1.37;
sky += hue*exp(-abs(fine-.635)*35.)*.13*haze;
sky += float3(.22,.27,.68)*a.r*exp(-abs(d.z)*9.)*.33;
sky += (a.b*2.7+b.b*.87+c.b*.37)*lerp(hue,white,.73)*(.68+.32*cos(time*2.2+43.*a.g));
sky += float3(.22,.4,.85)*exp(-185.*abs(distH))*(.25+a.r);
float2 whirl = float2(phi*.6366198+.22*travel+.052*time,lens*.34-.15*travel);
float3 f = Texture2DSample(atlas,atlasSampler,whirl).rgb;
float3 g = Texture2DSample(atlas,atlasSampler,whirl*float2(3.,2.3)+float2(.067*time,0.)).rgb;
float cloud = saturate(f.r*.64+g.g*.36);
float edge = r-rad;
float filament = .73+.27*cos(350.*r+2.*phi+12.*cloud-time*1.7);
float3 fire = lerp(hue,white,.09+cloud*cloud*.45);
float halo = exp(-max(0.,edge)*15.);
sky += fire*halo*(.28+cloud*cloud*2.1)*filament;
sky += fire*exp(-abs(edge-.018-.006*cloud)*530.)*1.8*cloud;
sky += hue*exp(-abs(edge-.065)*530.)*smoothstep(.46,.61,cloud);
sky += (fire*2.7+white*.8)*exp(-abs(edge)*220.);
sky += white*exp(-abs(edge)*780.)*4.4;
sky = lerp(float3(.0006,.0003,.002),sky,smoothstep(-.003,0.,edge));
// Slender fore arc of the luminous disk runs across the dark central sphere.
float front = saturate(1.-abs(disc.x)*1.6);
float s = disc.y+.042*front*front;
float thickness = .004+abs(disc.x)*.015;
float gate = smoothstep(.1,.77,dot(d,pole));
float diskNoise = Texture2DSample(atlas,atlasSampler,float2(disc.x*1.8-time*.17,disc.y*33.+cloud*.16)).g;
float arcEnergy = exp(-abs(s)/(thickness*(.18+diskNoise*1.28)));
sky += gate*((.18+diskNoise)*hue*exp(-abs(s)*28.)*1.8 + (white+fire)*arcEnergy*2.6);
sky += gate*white*exp(-abs(s)*740.)*2.;
// Three logarithmic star layers. Velocity, angular shear and streak length are
// independent at each depth. All motion is driven by the pause-aware spell clock.
float galacticR = log(max(.08,r));
float3 streaks = float3(0,0,0);
[unroll] for (int j=0; j<3; ++j)
{
    float depthV = 1.+(float)j*.71;
    float2 cell = float2(phi*.15915494*(152.+j*60.)+1.6*depthV*sin(1.7*galacticR-.55*time),
                galacticR*(5.-.8*j) - travel*(7.+j*3.1));
    float2 ix = floor(cell);
    float3 h = frac(float3(ix.xyx)*float3(.1031,.1030,.0973));
    h += dot(h,h.yzx+33.33);
    float2 rnd = frac((h.xx+h.yz)*h.zy);
    float2 pt = frac(cell)-.5;
    pt.x -= .7*(rnd.x-.5);
    float sizeV = .04+.12*rush+.035*j;
    float energy = exp(-abs(pt.x)*17.-abs(pt.y)*1.8/sizeV);
    float stalk = exp(-abs(pt.x)*29.-abs(pt.y+.07)*1.15/(sizeV+.05));
    float amp = smoothstep(.67,.97,rnd.y)*(1.-smoothstep(.34,.49,abs(pt.y)));
    streaks += (hue*stalk+white*energy*1.7)*amp*(.67+.88*rush);
}
sky += streaks * smoothstep(.175,.29,r);
float2 dustuv = float2(phi*.6366198+.05*travel,galacticR*.95-travel*.83);
float curlA = Texture2DSample(atlas,atlasSampler,dustuv).g;
float curlB = Texture2DSample(atlas,atlasSampler,dustuv*float2(6.,.15)+float2(.08*time,0.)).r;
sky += hue*pow(saturate(.6*curlA+.82*curlB),6.)*smoothstep(.22,.38,r)*(.32+1.5*rush);
sky += hue*exp(-abs(distH)*60.)*.055;
sky *= lerp(1.,.22+.13*rip,k);
float intro = 1.-smoothstep(1.61,1.69,inst);
return sky*(1.-intro)+intro*(float3(.001,.002,.013)+hue*(b.b*1.8+a.b)*.58+hue*.055*a.r*a.g);
