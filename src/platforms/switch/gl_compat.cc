#include <GLES2/gl2.h>
#include <vector>
#include <cmath>
#include <cstring>

void EnsureDataIsCorrectBitrate(char*, int*) {}

namespace {
GLuint g_prog = 0, g_tex_default = 0; float g_game_w = 640.0f, g_game_h = 480.0f;
extern "C" void ResetGL2State() { g_prog = 0; g_tex_default = 0; }
GLint g_uM = -1, g_uS = -1;
unsigned int g_mmode = 0x1700; // GL_MODELVIEW
float g_proj[16] = {1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1};
float g_screen_proj[16] = {1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1};
float g_modv[16] = {1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1};
std::vector<std::vector<float>> g_pstack, g_mstack;
float g_cur_col[4] = {1,1,1,1}, g_cur_uv[2] = {0,0};
GLenum g_prim = 0;
bool g_tex2d_enabled = false;
struct Vtx { float x, y, u, v, r, g, b, a; };
std::vector<Vtx> g_verts;

float* CurMat() { return (g_mmode == 0x1701) ? g_proj : g_modv; }

void MulMat4(float* out, const float* a, const float* b) {
  float r[16];
  for (int c=0; c<4; ++c)
    for (int row=0; row<4; ++row)
      r[c*4+row] = a[0*4+row]*b[c*4+0] + a[1*4+row]*b[c*4+1] + a[2*4+row]*b[c*4+2] + a[3*4+row]*b[c*4+3];
  std::memcpy(out, r, sizeof(r));
}

void InitGL2() {
  if (g_prog) return;
  const char* vs = "attribute vec2 aP;attribute vec2 aT;attribute vec4 aC;uniform mat4 uM;varying vec2 vT;varying vec4 vC;void main(){vT=aT;vC=aC;gl_Position=uM*vec4(aP,0.0,1.0);}";
  const char* fs = "precision mediump float;uniform sampler2D uS;varying vec2 vT;varying vec4 vC;void main(){gl_FragColor=texture2D(uS,vT)*vC;}";
  GLuint v = glCreateShader(GL_VERTEX_SHADER); glShaderSource(v,1,&vs,0); glCompileShader(v);
  GLuint f = glCreateShader(GL_FRAGMENT_SHADER); glShaderSource(f,1,&fs,0); glCompileShader(f);
  g_prog = glCreateProgram(); glAttachShader(g_prog,v); glAttachShader(g_prog,f);
  glBindAttribLocation(g_prog,0,"aP"); glBindAttribLocation(g_prog,1,"aT"); glBindAttribLocation(g_prog,2,"aC");
  glLinkProgram(g_prog); g_uM = glGetUniformLocation(g_prog, "uM"); g_uS = glGetUniformLocation(g_prog, "uS");
  glGenTextures(1, &g_tex_default); glBindTexture(GL_TEXTURE_2D, g_tex_default);
  unsigned int white = 0xFFFFFFFF; glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,1,1,0,GL_RGBA,GL_UNSIGNED_BYTE,&white);
  glBindTexture(GL_TEXTURE_2D, 0);
}
}
extern "C" {
void glClearDepth(double d) { glClearDepthf((GLfloat)d); }
void glMatrixMode(unsigned int m) { g_mmode = m; }
void glPushMatrix() {
  float* m = CurMat();
  auto& st = (g_mmode == 0x1701) ? g_pstack : g_mstack;
  st.emplace_back(m, m + 16);
}
void glPopMatrix() {
  auto& st = (g_mmode == 0x1701) ? g_pstack : g_mstack;
  if (!st.empty()) { std::memcpy(CurMat(), st.back().data(), 64); st.pop_back(); }
}
void glLoadIdentity() {
  float* m = CurMat(); std::memset(m,0,64); m[0]=m[5]=m[10]=m[15]=1.0f;
}
void glOrtho(double l, double r, double b, double t, double n, double f) {
  float o[16] = {0};
  o[0] = 2.0f/(r-l); o[5] = 2.0f/(t-b); o[10] = -2.0f/(f-n);
  o[12] = -(r+l)/(r-l); o[13] = -(t+b)/(t-b); o[14] = -(f+n)/(f-n); o[15] = 1.0f;
  std::memcpy(CurMat(), o, 64); if (r >= 640.0 && b >= 480.0) { g_game_w = (float)r; g_game_h = (float)b; std::memcpy(g_screen_proj, o, 64); }
}
void glTranslatef(float x, float y, float z) {
  float* m = CurMat();
  m[12] += m[0]*x + m[4]*y + m[8]*z;
  m[13] += m[1]*x + m[5]*y + m[9]*z;
}
void glRotatef(float deg, float, float, float z) {
  if (z == 0.0f) return;
  float* m = CurMat();
  float r = deg * 3.14159265f / 180.0f, c = std::cos(r), s = std::sin(r);
  float m0 = m[0], m1 = m[1], m4 = m[4], m5 = m[5];
  m[0] = m0*c + m4*s; m[1] = m1*c + m5*s; m[4] = -m0*s + m4*c; m[5] = -m1*s + m5*c;
}
}
extern "C" {
void glColor4ub(unsigned char r, unsigned char g, unsigned char b, unsigned char a) {
  g_cur_col[0]=r/255.0f; g_cur_col[1]=g/255.0f; g_cur_col[2]=b/255.0f; g_cur_col[3]=a/255.0f;
}
void glColor4f(float r, float g, float b, float a) { g_cur_col[0]=r; g_cur_col[1]=g; g_cur_col[2]=b; g_cur_col[3]=a; }
void glTexCoord2f(float u, float v) { g_cur_uv[0]=u; g_cur_uv[1]=v; }
void glTexCoord2i(int u, int v) { glTexCoord2f((float)u, (float)v); }
void glVertex2i(int x, int y) { g_verts.push_back({(float)x,(float)y,g_cur_uv[0],g_cur_uv[1],g_cur_col[0],g_cur_col[1],g_cur_col[2],g_cur_col[3]}); }
void glVertex2f(float x, float y) { g_verts.push_back({x,y,g_cur_uv[0],g_cur_uv[1],g_cur_col[0],g_cur_col[1],g_cur_col[2],g_cur_col[3]}); }
void glVertex3i(int x, int y, int) { glVertex2i(x, y); }
void glBegin(unsigned int mode) { g_prim = mode; g_verts.clear(); }
void glEnd() {
  if (g_verts.empty()) return;
  InitGL2(); if (getenv("RLVM_WIDE") && getenv("RLVM_WIDE")[0] == '1') glViewport(0, 0, 1280, 720); else { int vw = (int)(720.0f * (g_game_w / g_game_h)); if (vw > 1280) vw = 1280; glViewport((1280 - vw) / 2, 0, vw, 720); }
  // Preserve a caller-installed program (object tint/light shader sets one
  // via glUseProgramObjectARB). Previously this unconditionally switched to
  // g_prog, silently discarding object effects; only fall back to g_prog
  // when no program (or only our own) is bound.
  GLint caller_prog = 0;
  glGetIntegerv(0x8B8D /*GL_CURRENT_PROGRAM*/, &caller_prog);
  const bool use_caller = caller_prog != 0 && caller_prog != (GLint)g_prog;
  if (!use_caller) glUseProgram(g_prog);
  // Preserve the caller's blend state (e.g. additive for composite==1,
  // reverse-subtract for composite==2 in RenderToScreenAsObject): only
  // default an untouched blend to normal alpha blending.
  {
    GLint blend_src = 0, blend_dst = 0, blend_eq = 0;
    glGetIntegerv(0x0BE1 /*GL_BLEND_SRC*/, &blend_src);
    glGetIntegerv(0x0BE0 /*GL_BLEND_DST*/, &blend_dst);
    glGetIntegerv(0x8009 /*GL_BLEND_EQUATION*/, &blend_eq);
    glEnable(GL_BLEND);
    if (blend_src == GL_ONE && blend_dst == GL_ZERO &&
        blend_eq != GL_FUNC_REVERSE_SUBTRACT) {
      glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    }
  }
  GLenum m = (g_prim==7 && g_verts.size()==4) ? GL_TRIANGLE_FAN : (g_prim==7 ? GL_TRIANGLES : g_prim);
  glEnableVertexAttribArray(0); glEnableVertexAttribArray(1); glEnableVertexAttribArray(2);
  glVertexAttribPointer(0,2,GL_FLOAT,GL_FALSE,sizeof(Vtx),&g_verts[0].x);
  glVertexAttribPointer(1,2,GL_FLOAT,GL_FALSE,sizeof(Vtx),&g_verts[0].u);
  glVertexAttribPointer(2,4,GL_FLOAT,GL_FALSE,sizeof(Vtx),&g_verts[0].r);
  float mvp[16]; MulMat4(mvp, g_proj, g_modv);
  if (!use_caller) {
    glUniformMatrix4fv(g_uM,1,GL_FALSE,mvp);
    GLint uS = glGetUniformLocation(g_prog, "uS");
    if (uS >= 0) glUniform1i(uS,0);
  } else {
    GLint uM = glGetUniformLocation((GLuint)caller_prog, "uM");
    if (uM >= 0) glUniformMatrix4fv(uM,1,GL_FALSE,mvp);
  }
  GLint curTex=0; glGetIntegerv(GL_TEXTURE_BINDING_2D,&curTex);
  if (!curTex) glBindTexture(GL_TEXTURE_2D, g_tex_default);
  glDrawArrays(m,0,(GLsizei)g_verts.size());
  if (!curTex) glBindTexture(GL_TEXTURE_2D, 0);
  if (use_caller) glUseProgram((GLuint)caller_prog);
}
void glPushAttrib(unsigned int) {}
void glPopAttrib() {}
void glPointSize(float) {}
void glTexEnvf(unsigned int, unsigned int, float) {}
void glShadeModel(unsigned int) {}
void glDeleteObjectARB(unsigned int o) { glDeleteShader(o); glDeleteProgram(o); }
unsigned int glCreateShaderObjectARB(unsigned int t) { return glCreateShader(t); }
void glShaderSourceARB(unsigned int s, int c, const char** str, const int* l) { glShaderSource(s,c,str,l); }
void glCompileShaderARB(unsigned int s) { glCompileShader(s); }
unsigned int glCreateProgramObjectARB() { return glCreateProgram(); }
void glAttachObjectARB(unsigned int p, unsigned int s) { glAttachShader(p,s); }
void glLinkProgramARB(unsigned int p) { glLinkProgram(p); }
void glUseProgramObjectARB(unsigned int p) { glUseProgram(p); }
int glGetUniformLocationARB(unsigned int p, const char* n) { return glGetUniformLocation(p,n); }
void glUniform1iARB(int l, int v0) { if (l >= 0) glUniform1i(l,v0); }
void glUniform1fARB(int l, float v0) { if (l >= 0) glUniform1f(l,v0); }
void glUniform3fARB(int l, float v0, float v1, float v2) { if (l >= 0) glUniform3f(l,v0,v1,v2); }
void glUniform4fARB(int l, float v0, float v1, float v2, float v3) { if (l >= 0) glUniform4f(l,v0,v1,v2,v3); }
void glActiveTextureARB(unsigned int t) { glActiveTexture(t); }
void glMultiTexCoord2fARB(unsigned int, float u, float v) { glTexCoord2f(u,v); }
void glMultiTexCoord2iARB(unsigned int, int u, int v) { glTexCoord2f((float)u,(float)v); }
}
