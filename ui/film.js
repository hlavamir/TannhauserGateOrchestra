// ---------------------------------------------------------------------------
// The stage as light on film: colour fringes from the lens, glow, a print's colour curves, grain, dust.
// Players are lights: loudness = brightness, distance = out of focus,
// scatter and thin grain overlap = broken-up light, room length = afterglow.
// ---------------------------------------------------------------------------
function makeFilm(cv) {
  const g = cv.getContext('webgl2', { antialias: false, alpha: false, powerPreference: 'high-performance' });
  if (!g || !g.getExtension('EXT_color_buffer_float') && !g.getExtension('EXT_color_buffer_half_float')) return null;
  g.getExtension('OES_texture_float_linear');
  const VS = `#version 300 es
  out vec2 uv; void main(){ vec2 p=vec2((gl_VertexID<<1)&2,gl_VertexID&2); uv=p; gl_Position=vec4(p*2.-1.,0,1); }`;
  const H = `#version 300 es
  precision highp float; in vec2 uv; out vec4 o;`;
  const prog = fs => { const p = g.createProgram(); for (const [t, s] of [[g.VERTEX_SHADER, VS], [g.FRAGMENT_SHADER, H + fs]]) { const h = g.createShader(t); g.shaderSource(h, s); g.compileShader(h); if (!g.getShaderParameter(h, g.COMPILE_STATUS)) throw Error(g.getShaderInfoLog(h)); g.attachShader(p, h); } g.linkProgram(p); if (!g.getProgramParameter(p, g.LINK_STATUS)) throw Error(g.getProgramInfoLog(p));
    const u = {}, n = g.getProgramParameter(p, g.ACTIVE_UNIFORMS); for (let i = 0; i < n; i++) { const k = g.getActiveUniform(p, i).name.replace('[0]', ''); u[k] = g.getUniformLocation(p, k); } return { p, u }; };
  const scene = prog(`
  uniform vec2 R; uniform float T, keep; uniform vec2 map; uniform sampler2D prev;
  uniform vec4 P[8], Q[8], E0[8], E1[8]; uniform vec3 A[8], B[8];
  float h(vec2 p){ p=fract(p*vec2(123.34,456.21)); p+=dot(p,p+45.32); return fract(p.x*p.y); }
  float n(vec2 p){ vec2 i=floor(p), f=fract(p); f=f*f*(3.-2.*f); return mix(mix(h(i),h(i+vec2(1,0)),f.x),mix(h(i+vec2(0,1)),h(i+1.),f.x),f.y); }
  float en(int i,float y){ float b=clamp(map.x+map.y*y,0.,7.); int k=int(min(floor(b),6.)); float f=smoothstep(0.,1.,b-float(k));
    float a=k<4?E0[i][k]:E1[i][k-4], c=k+1<4?E0[i][k+1]:E1[i][k-3]; return mix(a,c,f); }
  void main(){
    vec2 x=vec2(uv.x,1.-uv.y)*R; vec3 s=vec3(0);
    for(int i=0;i<8;i++){
      float hh=max((P[i].w-P[i].z)*.5,4.), sd=Q[i].w, far=Q[i].y, gr=Q[i].z;
      vec2 q=vec2((x.x-P[i].x)/P[i].y,(x.y-(P[i].z+P[i].w)*.5)/(hh*1.06));
      if(abs(q.x)>2.2||abs(q.y)>2.2) continue;
      vec2 w=vec2(n(q*1.4+sd+T*.13),n(q*1.4-sd-T*.11))-.5;
      q+=w*(.2+.3*far);
      float d=length(q);
      float soft=.09+.72*far, m=1.-smoothstep(1.-soft*1.1,1.+soft*.6,d); if(m<=0.) continue;
      float e=en(i,x.y);
      float st=n(vec2(x.x*.075+sd*7.,x.y*.010-T*.35))*n(vec2(x.x*.31-sd,x.y*.045+T*.8))*3.;
      vec2 gp=x/3.4+vec2(0.,T*(.6+sd*.05)), c=floor(gp), r=vec2(h(c+sd),h(c.yx-sd)); float sp=step(.90,r.x)*(1.-smoothstep(.10,.30,length(fract(gp)-.35-.3*r.yx)))*(.35+.65*sin(T*(.8+2.*r.y)+r.y*60.)*sin(T*.7+r.x*90.))*6.;
      float tex=mix(1.,st*.85+max(sp,0.),gr);
      float side=q.x*.55+q.y*.75+(n(q*1.8+sd*3.+T*.09)-.5)*1.5;
      vec3 col=mix(A[i],B[i],smoothstep(-.75,.85,side));
      float br=.02+.95*pow(e,2.9);
      float rim=smoothstep(.55,.98,d)*(1.-far)*1.3;
      s+=(col*(1.+rim)+vec3(1.,.9,.78)*pow(m,3.)*pow(e,5.)*.45)*m*tex*br*Q[i].x;
    }
    o=vec4(mix(s,texture(prev,uv).rgb,keep),1);
  }`);
  // colour fringes: the picture in 12 sizes, the smaller ones feeding blue, the middle ones green, the larger ones red
  const lens = prog(`uniform sampler2D S; uniform float ca;
  void main(){ vec3 a=vec3(0), w=vec3(0); for(int i=0;i<12;i++){ float t=(float(i)+.5)/12.; vec3 k=max(1.-2.*abs(t-vec3(1.,.5,0.)),0.); a+=k*texture(S,.5+(uv-.5)*(1.-ca*(2.*t-1.))).rgb; w+=k; } o=vec4(a/w,1); }`);
  const high = prog(`uniform sampler2D S; uniform float th; void main(){ o=vec4(max(texture(S,uv).rgb-th,0.)/(1.-th),1); }`);
  const blur = prog(`uniform sampler2D S; uniform vec2 d; uniform float sg; void main(){ vec3 a=vec3(0); float w=0.; for(int i=-12;i<=12;i++){ float k=float(i)/12.*2.6, g=exp(-.5*k*k); a+=texture(S,uv+d*k*sg).rgb*g; w+=g; } o=vec4(a/w,1); }`);
  // glow, print colours, grain, dust.
  // printed(): dyes that leak into each other a little, then an S-curve for each, with cool shadows and warm lights
  const fin = prog(`uniform sampler2D S,B1,HA,B2,B3,N; uniform float film,T; uniform vec2 R,off; uniform vec4 dust; uniform float scr;
  float h(vec2 p){ p=fract(p*vec2(123.34,456.21)); p+=dot(p,p+45.32); return fract(p.x*p.y); }
  vec3 printed(vec3 x){
    x=vec3(dot(x,vec3(.95,.04,.01)),dot(x,vec3(.05,.90,.05)),dot(x,vec3(.01,.06,.93)));
    vec3 g=vec3(2.02,1.90,1.84), t=pow(x,g), k=pow(vec3(.44,.45,.46),g);
    return pow(t/(t+k)*vec3(1.10,1.02,.88),vec3(1./2.2));
  }
  void main(){
    vec3 l=texture(S,uv).rgb, near=texture(HA,uv).rgb;
    vec3 red=vec3(1.5,.5,.12)*max(near.r,max(near.g,near.b)), soft=(texture(B1,uv).rgb+texture(B2,uv).rgb+texture(B3,uv).rgb)*.28;
    l+=film*(red*.8+soft);
    vec2 c=uv-.5; l+=film*.0085*vec3(.95,1.,1.02)*(1.-1.2*dot(c,c));
    l=1.-exp(-l*1.35);
    vec3 e=pow(max(l,0.),vec3(1./2.2)), f=printed(max(l,0.));
    e=mix(e,f,film);
    vec3 nz=texture(N,gl_FragCoord.xy/256./1.25+off).rgb*2.-1.; nz=(nz*.2+(texture(N,gl_FragCoord.xy/256./1.25-off.yx).a*2.-1.)*.8)*2.4;
    float lum=dot(e,vec3(1./3.)); e+=film*.09*(.15+.85*sin(3.14159*clamp(lum,0.,1.)))*nz;
    float asp=R.x/R.y; vec2 p=vec2(uv.x*asp,uv.y), q=vec2(dust.x*asp,dust.y); float dd=length((p-q)*vec2(1.,1.+dust.w*2.)); e+=film*.35*(1.-smoothstep(dust.z*.4,dust.z,dd));
    e+=film*.022*(1.-smoothstep(0.,.0011,abs(uv.x-scr)))*step(.3,h(vec2(floor(uv.y*60.),floor(T*8.))));
    o=vec4(e,1);
  }`);
  const tex = (w, h, f = g.LINEAR) => { const t = g.createTexture(); g.bindTexture(g.TEXTURE_2D, t); g.texImage2D(g.TEXTURE_2D, 0, g.RGBA16F, w, h, 0, g.RGBA, g.HALF_FLOAT, null); for (const [k, v] of [[g.TEXTURE_MIN_FILTER, f], [g.TEXTURE_MAG_FILTER, f], [g.TEXTURE_WRAP_S, g.CLAMP_TO_EDGE], [g.TEXTURE_WRAP_T, g.CLAMP_TO_EDGE]]) g.texParameteri(g.TEXTURE_2D, k, v); const b = g.createFramebuffer(); g.bindFramebuffer(g.FRAMEBUFFER, b); g.framebufferTexture2D(g.FRAMEBUFFER, g.COLOR_ATTACHMENT0, g.TEXTURE_2D, t, 0); return { t, b, w, h }; };
  const noise = g.createTexture(); { const d = new Uint8Array(256 * 256 * 4); for (let i = 0; i < d.length; i++) d[i] = lim(128 + 53 * (Math.random() + Math.random() + Math.random() + Math.random() - 2) * 1.75, 0, 255); g.bindTexture(g.TEXTURE_2D, noise); g.texImage2D(g.TEXTURE_2D, 0, g.RGBA, 256, 256, 0, g.RGBA, g.UNSIGNED_BYTE, d); g.texParameteri(g.TEXTURE_2D, g.TEXTURE_MIN_FILTER, g.LINEAR); }
  g.bindVertexArray(g.createVertexArray());
  let w = 0, h = 0, a, b, c, q1, q2, q3, q4, q5, q6, tick = -1, off = [0, 0], dust = [0, 0, 0, 0], scr = .3, last = 0;
  const all = []; const size = (W, H) => { for (const t of all) { g.deleteTexture(t.t); g.deleteFramebuffer(t.b); } all.length = 0; const mk = k => { const t = tex(Math.max(2, Math.round(W / k)), Math.max(2, Math.round(H / k))); all.push(t); return t; }; a = mk(1.5); b = mk(1.5); c = mk(1.5); q1 = mk(4); q2 = mk(4); q3 = mk(4); q4 = mk(4); q5 = mk(8); q6 = mk(8); w = W; h = H; };
  const pass = (pr, dst, tx, set) => { g.useProgram(pr.p); g.bindFramebuffer(g.FRAMEBUFFER, dst ? dst.b : null); g.viewport(0, 0, dst ? dst.w : w, dst ? dst.h : h); let i = 0; for (const k in tx) { g.activeTexture(g.TEXTURE0 + i); g.bindTexture(g.TEXTURE_2D, tx[k]); g.uniform1i(pr.u[k], i++); } set(pr.u); g.drawArrays(g.TRIANGLES, 0, 3); };
  const still = matchMedia('(prefers-reduced-motion: reduce)').matches;
  return f => {       // f: { W, H, dpr, t, film, room, map, P, Q, E0, E1, A, B }
    const W = Math.round(f.W * f.dpr), H = Math.round(f.H * f.dpr); if (W !== w || H !== h) { cv.width = W; cv.height = H; size(W, H); }
    const dt = Math.min(.1, f.t - last); last = f.t;
    pass(scene, b, { prev: a.t }, u => { g.uniform2f(u.R, f.W, f.H); g.uniform1f(u.T, still ? 0 : f.t); g.uniform1f(u.keep, Math.exp(-dt / (.03 + .045 * f.room))); g.uniform2f(u.map, ...f.map); for (const k of ['P', 'Q', 'E0', 'E1']) g.uniform4fv(u[k], f[k]); g.uniform3fv(u.A, f.A); g.uniform3fv(u.B, f.B); }); [a, b] = [b, a];
    pass(lens, c, { S: a.t }, u => { g.uniform1f(u.ca, .013 * f.film); });
    pass(high, q1, { S: c.t }, u => g.uniform1f(u.th, .22));
    const bl = (src, tmp, dst, s) => { const sg = s * w; pass(blur, tmp, { S: src.t }, u => { g.uniform2f(u.d, 1 / w, 0); g.uniform1f(u.sg, sg); }); pass(blur, dst, { S: tmp.t }, u => { g.uniform2f(u.d, 0, 1 / h); g.uniform1f(u.sg, sg); }); };
    bl(q1, q2, q3, .004); bl(q3, q2, q4, .007); bl(q4, q2, q1, .0127); bl(q1, q5, q6, .045);   // q3 .004, q4 .008, q1 .015, q6 about .05 of the width
    const k = Math.floor(f.t * 18); if (k !== tick && !still) { tick = k; off = [Math.random(), Math.random()]; dust = Math.random() < .16 ? [Math.random(), Math.random(), .0015 + Math.random() ** 3 * .006, Math.random()] : [0, 0, 0, 0]; if (Math.random() < .02) scr = Math.random(); }
    pass(fin, null, { S: c.t, B1: q3.t, HA: q4.t, B2: q1.t, B3: q6.t, N: noise }, u => { g.uniform1f(u.film, f.film); g.uniform1f(u.T, f.t); g.uniform2f(u.R, f.W, f.H); g.uniform2f(u.off, ...off); g.uniform4f(u.dust, ...dust); g.uniform1f(u.scr, scr); });
  };
}
