// HLSL: lighting, sun shadows, procedural textures, water, sky, storm and the finishing passes.
// The surface shaders are ports of the web game's shaders, now in high dynamic range.
#pragma once

static const char *HLSL_COMMON = R"HLSL(
cbuffer Frame : register(b0) {
  float4x4 uVP; float4x4 uSh0; float4x4 uSh1;
  float4 uSunTime;  // sun xyz, time
  float4 uCamFog;   // camera xyz, fog density
  float4 uIsl;      // island cx, cy, half width, half height
  float4 uIslB;     // corner radius, has island, shadows on, shadow texel
  float4 uView;     // half width, half height, focal length, horizon
  float4 uDir;      // cos, sin, shadow filter size, far shadow texel
  float4 uStorm;    // x, y, radius, height
  float4 uBroken[12];
};
cbuffer Obj : register(b1) { float4x4 uModel; float4 uTint; float4 uFlags; };  // flags: fog scale, shadow scale
Texture2D<float> gSh0 : register(t0);
Texture2D<float> gSh1 : register(t1);
SamplerComparisonState gCmp : register(s0);

float mod_(float x, float y) { return x - y * floor(x / y); }
float hashf(float2 p) { p = frac(p * float2(123.34, 456.21)); p += dot(p, p + 45.32); return frac(p.x * p.y); }
float vn(float2 p) {
  float2 i = floor(p), f = frac(p); f = f * f * (3. - 2. * f);
  return lerp(lerp(hashf(i), hashf(i + float2(1, 0)), f.x), lerp(hashf(i + float2(0, 1)), hashf(i + float2(1, 1)), f.x), f.y);
}
float fbm(float2 p) {
  float a = .5, s = 0.;
  [unroll] for (int i = 0; i < 4; i++) { s += a * vn(p); p = p * 2.03 + float2(17.1, 9.7); a *= .5; }
  return s;
}
float3 lin3(float3 c) { return pow(max(c, 0.), 2.2); }
float3 skyLin(float3 d) {
  float z = saturate(d.z);
  float3 hor = lin3(float3(.76, .86, .95)), zen = lin3(float3(.14, .38, .80));
  float3 c = lerp(hor, zen, pow(z, .5));
  float sd = max(dot(d, uSunTime.xyz), 0.);
  c += lin3(float3(1., .82, .55)) * (pow(sd, 5.) * .18 + pow(sd, 40.) * .45);
  c += float3(1., .95, .85) * smoothstep(.9993, .9997, sd) * 14.;
  return c;
}
float3 skyFull(float3 d) {
  float3 c = skyLin(d);
  if (d.z > .015) {
    float2 uv = d.xy / (d.z + .14) * 1.5 + float2(uSunTime.w * .01, 0.);
    float dn = fbm(uv) + .08 * fbm(uv * 4.7) - .04;
    float cl = smoothstep(.48, .8, dn);
    float3 cc = lerp(lin3(float3(.66, .70, .78)), lin3(float3(1, 1, 1)), smoothstep(.5, .95, dn));
    cc *= 1. + pow(max(dot(d, uSunTime.xyz), 0.), 6.) * .8;
    c = lerp(c, cc * 1.15, cl * smoothstep(.015, .22, d.z) * .9);
  }
  float hl = .035 + .05 * fbm(float2(atan2(d.y, d.x) * 2.5, 3.));
  if (d.z > 0. && d.z < hl) {
    float3 hc = lerp(lin3(float3(.42, .55, .62)), lin3(float3(.70, .80, .90)), smoothstep(0., hl, d.z) * .8);
    c = lerp(c, hc, (1. - smoothstep(hl - .012, hl, d.z)) * .85);
  }
  return c;
}
float pcf(Texture2D<float> map, float2 uv, float ref, float texel, int k) {
  float r = 0.; float n = 0.;
  for (int y = -k; y <= k; y++)
    for (int x = -k; x <= k; x++) { r += map.SampleCmpLevelZero(gCmp, uv + float2(x, y) * texel, ref); n += 1.; }
  return r / n;
}
float shadowAt(float3 wp, float3 N) {
  if (uIslB.z < .5) return 1.;
  float3 s = mul(uSh0, float4(wp + N * 1.6, 1.)).xyz;
  float2 uv = float2(s.x * .5 + .5, .5 - s.y * .5);
  int k = (int)uDir.z;
  if (uv.x > .015 && uv.x < .985 && uv.y > .015 && uv.y < .985 && s.z < 1.) return pcf(gSh0, uv, s.z - .00045, uIslB.w, k);
  if (uDir.w <= 0.) return 1.;
  s = mul(uSh1, float4(wp + N * 6., 1.)).xyz;
  uv = float2(s.x * .5 + .5, .5 - s.y * .5);
  if (uv.x > .01 && uv.x < .99 && uv.y > .01 && uv.y < .99 && s.z < 1.) return pcf(gSh1, uv, s.z - .0006, uDir.w, min(k, 1));
  return 1.;
}
float3 fogged(float3 c, float dist, float density) {
  float f = 1. - exp(-pow(max(dist * density, 0.), 1.6));
  return lerp(c, lin3(float3(.74, .85, .95)) * 1.05, saturate(f));
}
)HLSL";

static const char *HLSL_SCENE = R"HLSL(
struct VIn { float3 p : POSITION; float3 n : NORMAL; float3 c : COLOR; float m : MAT; };
struct VOut { float4 pos : SV_Position; float3 wp : TEXCOORD0; float3 n : TEXCOORD1; float3 c : TEXCOORD2; float m : TEXCOORD3; };
VOut vsMesh(VIn i) {
  VOut o;
  float4 w = mul(uModel, float4(i.p, 1.));
  o.wp = w.xyz;
  o.n = mul((float3x3)uModel, i.n);
  o.c = i.c; o.m = i.m;
  o.pos = mul(uVP, w);
  return o;
}
float4 vsShadow(VIn i) : SV_Position { return mul(uVP, mul(uModel, float4(i.p, 1.))); }

bool hitPane(float4 b, float3 p) {
  if (b.w < .5) return false;
  float3 d = abs(p - float3(b.x, b.y, 72.));
  if (d.z > 22.) return false;
  return b.w < 1.5 ? (d.x < 27. && d.y < b.z) : (d.y < 27. && d.x < b.z);
}
float4 psWorld(VOut i) : SV_Target {
  float3 N = normalize(i.n); bool vert = abs(N.z) < .6; float m = i.m; float3 P = i.wp;
  float2 uv = vert ? float2(abs(N.x) > abs(N.y) ? P.y : P.x, P.z) : P.xy;
  float3 al = i.c; float spec = 0., gloss = 24., emis = 0.;
  float dist = length(P - uCamFog.xyz); float nearK = 1. - smoothstep(500., 2500., dist);
  if (m < .5) {}
  else if (m < 1.5) {
    float n = fbm(uv * .06); al *= .86 + .26 * n; al *= .95 + .1 * vn(uv * .9);
    if (vert) {
      // bricks, fading out with distance so they never shimmer
      float bk = 1. - smoothstep(250., 900., dist);
      float row = floor(uv.y / 9.), bx = mod_(uv.x + mod_(row, 2.) * 11., 22.);
      float mortar = smoothstep(0., .9, bx) * smoothstep(0., .9, mod_(uv.y, 9.));
      al *= 1. - bk * (.16 * (1. - mortar) + .09 * (hashf(float2(floor((uv.x + mod_(row, 2.) * 11.) / 22.), row)) - .5));
      float cu = mod_(uv.x, 130.), cz = uv.y;
      bool win = cu > 38. && cu < 92. && cz > 50. && cz < 94.;
      bool frm = cu > 34. && cu < 96. && cz > 46. && cz < 98.;
      if (frm && !win) al = float3(.93, .92, .88);
      bool brk = false;
      if (win) { [unroll] for (int k = 0; k < 12; k++) if (hitPane(uBroken[k], P)) brk = true; }
      if (win && brk) { al = float3(.025, .03, .035) + .3 * step(.72, vn(uv * .6)) * float3(.8, .9, 1.); spec = 0.; }
      else if (win && nearK > .02) {
        float refl = .5 + .5 * fbm(uv * .05); al = lerp(float3(.10, .15, .20), float3(.45, .62, .75), refl * .7); spec = 1.4; gloss = 60.;
        if (abs(cu - 65.) < 1.3 || abs(cz - 72.) < 1.3) { al = float3(.85, .85, .82); spec = .1; }
      } else if (win) al = float3(.2, .28, .36);
      if (cz < 9.) al *= .55 + .25 * vn(uv * .7);
    }
  } else if (m < 2.5) {
    if (!vert) {
      float row = floor(uv.y / 12.), off = mod_(row, 2.) * 9., tx = mod_(uv.x + off, 18.);
      float ln = smoothstep(0., 1.3, tx) * smoothstep(0., 1.3, mod_(uv.y, 12.));
      al *= .62 + .38 * ln; al *= .82 + .34 * hashf(float2(floor((uv.x + off) / 18.), row));
    } else al *= .82 + .2 * vn(uv * .4);
    spec = .15;
  } else if (m < 3.5) {
    float u = uv.x, pl = floor(u / 15.), ln = smoothstep(0., 1.2, mod_(u, 15.));
    float gr = fbm(float2(u * .5, uv.y * .03 + pl * 3.7));
    al *= (.7 + .4 * gr) * (.78 + .22 * ln) * (.88 + .22 * hashf(float2(pl, 2.))); spec = .2;
  } else if (m < 4.5) {
    float n = fbm(uv * .04); al *= .8 + .3 * n; al *= .93 + .1 * vn(uv * 1.3);
    if (vert) {
      if (mod_(uv.x, 160.) < 1.6) al *= .55;
      float st = saturate(1. - uv.y / 260.); al *= 1. - .25 * st * fbm(float2(uv.x * .08, uv.y * .02));
    } else al *= .9 + .15 * fbm(uv * .1);
    spec = .12;
  } else if (m < 5.5) { al *= .9 + .2 * vn(P.xy * 1.7 + P.z * 1.3); spec = .1; gloss = 12.; }
  else if (m < 6.5) { al *= .94 + .1 * fbm(P.xy * .9 + P.z * .5); spec = .25; gloss = 18.; }
  else if (m < 7.5) { spec = 1.1; gloss = 34.; al *= .9 + .2 * fbm(uv * .5); }
  else if (m < 8.5) { emis = 1.; }
  else if (m < 9.5) { spec = .5; gloss = 28.; }
  else if (m < 10.5) {  // asphalt with a painted centre line
    al *= .82 + .3 * vn(P.xy * .35) + .08 * vn(P.xy * 1.7); spec = .08;
  }
  float3 V = normalize(uCamFog.xyz - P);
  if (dot(N, V) < 0. && m < 9.5) N = -N;
  float3 sun = uSunTime.xyz;
  float ndl = max(dot(N, sun), 0.);
  float sh = lerp(1., shadowAt(P, N), uFlags.y);
  float ao = vert ? lerp(.52, 1., smoothstep(0., 60., P.z)) : 1.;
  float3 a = lin3(al); float3 sunC = float3(3.1, 2.7, 2.1);
  float3 sky = lerp(float3(.10, .115, .13), float3(.30, .44, .72), N.z * .5 + .5) * 1.15;
  float3 c = a * (sunC * ndl * sh + sky * ao);
  float3 H = normalize(sun + V);
  c += sunC * spec * pow(max(dot(N, H), 0.), gloss) * sh * ndl;
  c += skyLin(reflect(-V, N)) * spec * .12 * pow(1. - max(dot(N, V), 0.), 3.);
  c += a * emis * 3.2;
  c = fogged(c, dist, uCamFog.w * uFlags.x);
  return float4(c * uTint.rgb, uTint.a);
}

struct SkyOut { float4 pos : SV_Position; float3 d : TEXCOORD0; };
SkyOut vsSky(uint id : SV_VertexID) {
  SkyOut o;
  float2 p = float2(id == 1 ? 3. : -1., id == 2 ? 3. : -1.);
  float px = uView.x + p.x * uView.x, py = uView.y - p.y * uView.y;
  o.d = float3((px - uView.x) / uView.z, (uView.w - py) / uView.z, 1.);
  o.pos = float4(p, 0., 1.);
  return o;
}
float4 psSky(SkyOut i) : SV_Target {
  float3 v = i.d;
  float3 d = normalize(float3(uDir.x * v.z - uDir.y * v.x, uDir.y * v.z + uDir.x * v.x, v.y));
  return float4(skyFull(d), 1.);
}

struct GOut { float4 pos : SV_Position; float3 wp : TEXCOORD0; };
GOut vsGround(float3 p : POSITION) { GOut o; o.wp = p; o.pos = mul(uVP, float4(p, 1.)); return o; }
float landDepth(float2 p) {
  float2 q = abs(p - uIsl.xy) - (uIsl.zw - uIslB.x);
  return length(max(q, 0.)) + min(max(q.x, q.y), 0.) - uIslB.x;
}
float4 psGround(GOut i) : SV_Target {
  float2 p = i.wp.xy; float3 V = uCamFog.xyz - i.wp; float d = length(V); V /= d;
  float shore = uIslB.y > .5 ? landDepth(p) : -9999.;
  float3 col; float far = smoothstep(500., 3200., d); float t = uSunTime.w; float3 sun = uSunTime.xyz;
  if (shore > 0.) {
    float amp = lerp(1., .15, smoothstep(400., 3500., d));
    float2 w1 = float2(sin(p.x * .021 + t * 1.1) + sin(p.y * .017 - t * .8), cos(p.x * .015 - t * .7) + cos(p.y * .023 + t * 1.3));
    float2 w2 = float2(vn(p * .07 + t * .35) - .5, vn(p.yx * .08 - t * .3) - .5);
    float3 n = normalize(float3(-(w1 * .05 + w2 * .9) * amp, 1.));
    float3 R = reflect(-V, n); R.z = abs(R.z);
    float fr = .03 + .97 * pow(1. - max(dot(n, V), 0.), 5.);
    float3 body = lerp(lin3(float3(.10, .55, .56)), lin3(float3(.01, .12, .28)), smoothstep(0., 1600., shore));
    col = lerp(body, skyFull(R), saturate(fr * 1.1));
    col += float3(3., 2.5, 1.8) * pow(max(dot(R, sun), 0.), 220.) * 2.;
    float foam = (1. - smoothstep(0., 80., shore + sin(t * 1.3 + shore * .05) * 14.)) * (.55 + .45 * vn(p * .15 + t * .3));
    col = lerp(col, float3(.9, .95, .97), foam * .85);
  } else {
    float lowf = fbm(p * .0021), midf = fbm(p * .012 + 3.);
    float fine = vn(p * .8) * .5 + vn(p * 2.4) * .35 + vn(p * 7.) * .15;
    float3 g1 = lin3(float3(.17, .33, .10)), g2 = lin3(float3(.30, .44, .13)), g3 = lin3(float3(.40, .38, .19));
    float3 gr = lerp(g1, g2, smoothstep(.3, .7, lowf)); gr = lerp(gr, g3, smoothstep(.55, .8, midf) * .45);
    gr *= .72 + .55 * lerp(fine, .5, far);
    float dirt = smoothstep(.7, .82, fbm(p * .0055 + 9.));
    gr = lerp(gr, lin3(float3(.40, .31, .21)) * (.8 + .35 * fine), dirt * .75);
    float sk = uIslB.y > .5 ? smoothstep(-190., -100., shore) : 0.;
    float3 sand = lin3(float3(.83, .75, .55)) * (.8 + .35 * fine);
    float wet = uIslB.y > .5 ? smoothstep(-40., -4., shore) : 0.; sand *= 1. - .38 * wet;
    float3 a = lerp(gr, sand, sk);
    float sh = shadowAt(i.wp, float3(0, 0, 1));
    float ndl = max(sun.z, 0.);
    col = a * (float3(3.1, 2.7, 2.1) * ndl * sh + float3(.30, .44, .72) * 1.1);
  }
  return float4(fogged(col, d, uCamFog.w), 1.);
}

struct StOut { float4 pos : SV_Position; float3 wp : TEXCOORD0; };
StOut vsStorm(float3 p : POSITION) {
  StOut o; o.wp = float3(uStorm.xy + p.xy * uStorm.z, p.z * uStorm.w);
  o.pos = mul(uVP, float4(o.wp, 1.)); return o;
}
float4 psStorm(StOut i) : SV_Target {
  float t = uSunTime.w;
  float ang = atan2(i.wp.y - uStorm.y, i.wp.x - uStorm.x);
  float n = fbm(float2(ang * 70. + t * .5, i.wp.z * .012 - t * .6));
  float h = 1. - smoothstep(300., 1100., i.wp.z);
  float a = (.2 + .3 * n) * (.55 + .45 * h);
  a += .35 * (1. - smoothstep(0., 80., i.wp.z));
  float d = length(i.wp - uCamFog.xyz); a *= 1. - .35 * smoothstep(0., 7000., d);
  float3 c = lin3(lerp(float3(.42, .12, .85), float3(.78, .45, 1.), n)) * (1.2 + .8 * h);
  return float4(c, clamp(a, 0., .85));
}

struct FxIn { float3 p : POSITION; float2 uv : TEXCOORD0; float4 c : COLOR; };
struct FxOut { float4 pos : SV_Position; float2 uv : TEXCOORD0; float4 c : COLOR; };
FxOut vsFx(FxIn i) { FxOut o; o.pos = mul(uVP, float4(i.p, 1.)); o.uv = i.uv; o.c = i.c; return o; }
float4 psFx(FxOut i) : SV_Target {
  float r = length(i.uv * 2. - 1.);
  float a = exp(-r * r * 3.2) * (1. - smoothstep(.85, 1., r));
  return float4(lin3(i.c.rgb) * 2.6, i.c.a * a);
}
)HLSL";

static const char *HLSL_POST = R"HLSL(
cbuffer Post : register(b0) { float4 uTexel; float4 uAmount; };  // texel size; bloom, exposure, time, sharpen
Texture2D gA : register(t0);
Texture2D gB : register(t1);
SamplerState gLin : register(s0);
struct V { float4 pos : SV_Position; float2 uv : TEXCOORD0; };
V vsFull(uint id : SV_VertexID) {
  V o; float2 uv = float2((id << 1) & 2, id & 2);
  o.uv = uv; o.pos = float4(uv * float2(2, -2) + float2(-1, 1), 0, 1); return o;
}
float3 box4(float2 uv) {
  float2 t = uTexel.xy;
  return (gA.Sample(gLin, uv + float2(-t.x, -t.y)).rgb + gA.Sample(gLin, uv + float2(t.x, -t.y)).rgb +
          gA.Sample(gLin, uv + float2(-t.x, t.y)).rgb + gA.Sample(gLin, uv + float2(t.x, t.y)).rgb) * .25;
}
float4 psBright(V i) : SV_Target {
  float3 c = box4(i.uv);
  float l = max(c.r, max(c.g, c.b));
  return float4(c * saturate((l - 1.6) / max(l, .001)), 1.);
}
float4 psDown(V i) : SV_Target { return float4(box4(i.uv), 1.); }
float4 psUp(V i) : SV_Target {
  float2 t = uTexel.xy; float3 c = 0;
  [unroll] for (int y = -1; y <= 1; y++)
    [unroll] for (int x = -1; x <= 1; x++) c += gA.Sample(gLin, i.uv + float2(x, y) * t).rgb * ((2 - abs(x)) * (2 - abs(y)) / 16.);
  return float4(c, 1.);
}
float3 aces(float3 x) { return saturate((x * (2.51 * x + .03)) / (x * (2.43 * x + .59) + .14)); }
float4 psComposite(V i) : SV_Target {
  float2 t = uTexel.xy;
  float3 c = gA.Sample(gLin, i.uv).rgb;
  if (uAmount.w > 0.) {  // light sharpening, mostly useful when drawing below the screen's resolution
    float3 n = (gA.Sample(gLin, i.uv + float2(t.x, 0)).rgb + gA.Sample(gLin, i.uv - float2(t.x, 0)).rgb +
                gA.Sample(gLin, i.uv + float2(0, t.y)).rgb + gA.Sample(gLin, i.uv - float2(0, t.y)).rgb) * .25;
    c = max(c + (c - n) * uAmount.w, 0.);
  }
  c += gB.Sample(gLin, i.uv).rgb * uAmount.x;
  float2 q = i.uv - .5;
  c *= uAmount.y * (1. - .34 * pow(saturate(dot(q, q) * 2.), 1.6));
  float3 o = pow(aces(c * .95), 1. / 2.2);
  o += (frac(sin(dot(i.pos.xy + uAmount.z, float2(12.9898, 78.233))) * 43758.5453) - .5) / 255.;
  return float4(o, 1.);
}
)HLSL";
