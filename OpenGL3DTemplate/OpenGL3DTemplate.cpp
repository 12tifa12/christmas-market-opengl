/*
 =============================================================================
   DMET B402 Computer Graphics - Assignment 2
   "A Snowy Evening at the Christmas Market"
 -----------------------------------------------------------------------------
   CONTROLS
     Arrow keys ....... move the visitor (relative to where the camera looks)
     W / S ............ camera forward / backward      (in Follow view: zoom)
     A / D ............ camera left / right
     Q / E ............ camera up / down
     J / L ............ camera look left / right
     I / K ............ camera look up / down
     1 / 2 / 3 ........ Front / Side / Top view
     4 ................ Follow-the-visitor view
     SPACE ............ start / stop all animations
     R ................ put the visitor back at the entrance
     H ................ show / hide the help text
     ESC .............. quit
 -----------------------------------------------------------------------------
   FILE LAYOUT
     1. Includes & global settings
     2. Small helpers (maths, colours, primitive wrappers)
     3. Sound (bonus)
     4. Camera, visitor, snow, obstacles (state)
     5. Models: ground, boundaries, tree, carousel, pyramid, stalls,
                snowman, sleigh, lamp posts, string lights, visitor, snow, sky
     6. Lights, HUD, display
     7. Input, timer (animation loop), main
   World units: 1 unit ~ 1 metre. The market square is x,z in [-20, 20],
   the ground is at y = 0 and +y is up. The front of the market (entrance)
   is at z = +20, the back (behind the tree) is at z = -20.
 =============================================================================
*/

// ============================================================================
// 1. INCLUDES & GLOBAL SETTINGS
// ============================================================================
#define _CRT_SECURE_NO_WARNINGS   // lets Visual Studio accept sprintf / fopen / strcat
#include <stdlib.h>   // must be included BEFORE glut.h (avoids the 'exit' redefinition error)
#include <stdio.h>
#include <string.h>
#include <math.h>
#include <ctype.h>
#include <windows.h>
#include <mmsystem.h> // PlaySound / mciSendString for the sound bonus
#pragma comment(lib, "winmm.lib")

#define GLUT_API_VERSION 4 // unlocks glutKeyboardUpFunc / glutSpecialUpFunc in the course glut.h
#include <glut.h>

const float PI = 3.14159265f;

int winW = 1280, winH = 720;      // window size
GLUquadric* quad = NULL;          // used by gluCylinder / gluDisk

// --- animation state ---
bool  animOn = false;   // toggled with SPACE
float animTime = 0.0f;  // only advances while animations are ON (so everything freezes when OFF)
float realTime = 0.0f;  // always advances (snow, flickers that should never stop)
bool  showHelp = true;

// --- keyboard state (held keys give smooth movement) ---
bool keyHeld[256];
bool arrowUp = false, arrowDown = false, arrowLeft = false, arrowRight = false;

// --- market layout (all positions are on the ground plane: x, z) ---
const float SQUARE_HALF = 20.0f;   // the market square is 40 x 40
const float WALK_LIMIT  = 19.2f;   // the visitor must stay inside this

const float TREE_X = 0.0f,     TREE_Z = -9.0f;
const float CAROUSEL_X = -11.0f, CAROUSEL_Z = -9.0f;
const float PYRAMID_X = 11.0f,  PYRAMID_Z = -9.0f;
const float SNOWMAN_X = -6.5f,  SNOWMAN_Z = 15.0f;
const float SLEIGH_X = 11.0f,   SLEIGH_Z = 12.0f;

const float STALL_W = 5.0f;    // stall width  (along its local x)
const float STALL_D = 3.5f;    // stall depth  (along its local z, the open side faces +z)

struct StallInfo { float x, z, rotY; int type; };
StallInfo stalls[3] = {
	{ -11.0f,  2.0f,  90.0f, 0 },   // gingerbread stall   (left side, opens to +x)
	{  11.0f,  2.0f, -90.0f, 1 },   // mulled wine stall   (right side, opens to -x)
	{ -11.0f, 10.0f,  90.0f, 2 }    // ornaments stall     (left side, opens to +x)
};

const int LAMP_COUNT = 4;
float lampX[LAMP_COUNT] = { -4.5f, 4.5f, -4.5f, 4.5f };
float lampZ[LAMP_COUNT] = { -2.0f, -2.0f, 8.0f, 8.0f };

const int PILE_COUNT = 6;
float pileX[PILE_COUNT] = { -17.0f, 16.5f, 17.0f, -16.5f, 16.5f, -16.5f };
float pileZ[PILE_COUNT] = {  17.0f, -16.0f, 17.5f, -17.0f,  5.5f,  4.0f };

// ============================================================================
// 2. SMALL HELPERS
// ============================================================================
float toRad(float deg) { return deg * PI / 180.0f; }
float frand(float a, float b) { return a + (b - a) * (rand() / (float)RAND_MAX); }

// Deterministic pseudo-random value in [0,1] for a grid cell (used for tile/window variety)
float hash2(int i, int j) {
	unsigned int n = (unsigned int)i * 374761393u + (unsigned int)j * 668265263u;
	n = (n ^ (n >> 13)) * 1274126177u;
	return (n & 0xFFFF) / 65535.0f;
}

// Six festive colours. paletteColor(x) blends smoothly between them,
// so feeding it animTime gives a continuous colour-change animation.
const float PALETTE[6][3] = {
	{ 1.00f, 0.15f, 0.15f },  // red
	{ 1.00f, 0.80f, 0.10f },  // gold
	{ 0.20f, 0.50f, 1.00f },  // blue
	{ 0.20f, 0.95f, 0.30f },  // green
	{ 1.00f, 0.40f, 0.90f },  // pink
	{ 1.00f, 1.00f, 1.00f }   // white
};
void paletteColor(float x) {
	int i = (int)floor(x);
	float f = x - (float)i;
	i %= 6; if (i < 0) i += 6;
	int j = (i + 1) % 6;
	glColor3f(PALETTE[i][0] * (1 - f) + PALETTE[j][0] * f,
	          PALETTE[i][1] * (1 - f) + PALETTE[j][1] * f,
	          PALETTE[i][2] * (1 - f) + PALETTE[j][2] * f);
}

// Glowing things (bulbs, flames, windows) ignore lighting so they look lit-up.
void glowBegin() { glDisable(GL_LIGHTING); }
void glowEnd()   { glEnable(GL_LIGHTING); }

// ---------- primitive wrappers ----------
// CUBE: a box centred at (x,y,z) with size (sx,sy,sz)
void drawBox(float x, float y, float z, float sx, float sy, float sz) {
	glPushMatrix();
	glTranslatef(x, y, z);
	glScalef(sx, sy, sz);
	glutSolidCube(1.0);
	glPopMatrix();
}

// SPHERE centred at (x,y,z)
void drawSphere(float x, float y, float z, float r) {
	glPushMatrix();
	glTranslatef(x, y, z);
	glutSolidSphere(r, 16, 16);
	glPopMatrix();
}

// SPHERE scaled into an ellipsoid
void drawEllipsoid(float x, float y, float z, float sx, float sy, float sz) {
	glPushMatrix();
	glTranslatef(x, y, z);
	glScalef(sx, sy, sz);
	glutSolidSphere(1.0, 16, 16);
	glPopMatrix();
}

// CYLINDER (gluCylinder) standing on (x,y,z) and going UP by h.
// Both ends are closed with DISKS (gluDisk).
void drawCylinder(float x, float y, float z, float rBottom, float rTop, float h, int slices = 16) {
	glPushMatrix();
	glTranslatef(x, y, z);
	glRotatef(-90, 1, 0, 0);                 // gluCylinder grows along +z, turn it to +y
	gluCylinder(quad, rBottom, rTop, h, slices, 1);
	glPushMatrix();                          // bottom cap (facing down)
	glRotatef(180, 1, 0, 0);
	gluDisk(quad, 0, rBottom, slices, 1);
	glPopMatrix();
	glTranslatef(0, 0, h);                   // top cap (facing up)
	gluDisk(quad, 0, rTop, slices, 1);
	glPopMatrix();
}

// CONE standing on (x,y,z) pointing UP
void drawCone(float x, float y, float z, float r, float h, int slices = 16) {
	glPushMatrix();
	glTranslatef(x, y, z);
	glRotatef(-90, 1, 0, 0);                 // glutSolidCone points along +z, turn it to +y
	glutSolidCone(r, h, slices, 2);
	glPopMatrix();
}

// TORUS lying flat (horizontal ring) centred at (x,y,z)
void drawRing(float x, float y, float z, float tube, float radius, int sides = 8, int rings = 24) {
	glPushMatrix();
	glTranslatef(x, y, z);
	glRotatef(90, 1, 0, 0);                  // glutSolidTorus lies in the xy plane, lay it down
	glutSolidTorus(tube, radius, sides, rings);
	glPopMatrix();
}

// CYLINDER between two arbitrary points (used for legs, wires, branches)
void drawCylinderBetween(float x1, float y1, float z1, float x2, float y2, float z2, float r, int slices = 8) {
	float dx = x2 - x1, dy = y2 - y1, dz = z2 - z1;
	float len = sqrt(dx * dx + dy * dy + dz * dz);
	if (len < 0.0001f) return;
	glPushMatrix();
	glTranslatef(x1, y1, z1);
	// rotate the +z axis onto the direction (dx,dy,dz): axis = z x d, angle = acos(dz/len)
	float angle = acos(dz / len) * 180.0f / PI;
	if (fabs(dx) < 0.0001f && fabs(dy) < 0.0001f) {
		if (dz < 0) glRotatef(180, 1, 0, 0);
	} else {
		glRotatef(angle, -dy, dx, 0);
	}
	gluCylinder(quad, r, r, len, slices, 1);
	glPopMatrix();
}

// A gift box: CUBE + two ribbon CUBES + TORUS bow. Base sits on the origin.
void drawGift(float s, float r, float g, float b, float rr, float rg, float rb) {
	glColor3f(r, g, b);
	drawBox(0, s / 2, 0, s, s, s);
	glColor3f(rr, rg, rb);
	drawBox(0, s / 2, 0, s * 1.02f, s * 1.02f, s * 0.18f);
	drawBox(0, s / 2, 0, s * 0.18f, s * 1.02f, s * 1.02f);
	glPushMatrix();
	glTranslatef(0, s + 0.05f, 0);
	glRotatef(45, 0, 1, 0);
	glutSolidTorus(0.025, 0.07, 6, 12);
	glRotatef(90, 0, 1, 0);
	glutSolidTorus(0.025, 0.07, 6, 12);
	glPopMatrix();
}

// Stroke text centred on the origin in the xy plane (used on the stall signs)
void drawSignText(const char* text, float maxWidth, float capHeight) {
	float w = 0;
	for (const char* p = text; *p; p++) w += glutStrokeWidth(GLUT_STROKE_ROMAN, *p);
	float s = capHeight / 100.0f;            // roman capitals are ~100 units tall
	if (w * s > maxWidth) s = maxWidth / w;
	glPushMatrix();
	glScalef(s, s, s);
	glTranslatef(-w / 2, -50, 0);
	for (const char* p = text; *p; p++) glutStrokeCharacter(GLUT_STROKE_ROMAN, *p);
	glPopMatrix();
}

// ============================================================================
// 3. SOUND (BONUS)
//    The program needs no sound files: at start-up a tiny synthesizer below
//    creates the music and the 3 effects as .wav files in the Windows temp
//    folder (%TEMP%\ChristmasMarketSounds\).
//    Background music: MCI ("mpegvideo" device) so it can loop and play at the
//    same time as the effects. Effects: PlaySound (asynchronous).
// ============================================================================
char soundDir[MAX_PATH] = "";
const int SAMPLE_RATE = 22050;             // samples per second (mono)
unsigned int noiseSeed = 7;

float noise() {                            // random value in [-1, 1] (for bells / whoosh)
	noiseSeed = noiseSeed * 1103515245u + 12345u;
	return ((noiseSeed >> 8) & 0xFFFF) / 32767.5f - 1.0f;
}
float midiToFreq(int note) { return 440.0f * pow(2.0f, (note - 69) / 12.0f); }

// A bell-like note: a few harmonics with a fast attack and an exponential fade-out
void addBell(float* buf, int len, float start, float freq, float dur, float amp, float decay) {
	const float mult[4] = { 1.0f, 2.0f, 3.0f, 4.2f };
	const float gain[4] = { 1.0f, 0.45f, 0.2f, 0.12f };
	int s0 = (int)(start * SAMPLE_RATE), n = (int)(dur * SAMPLE_RATE);
	for (int i = 0; i < n && s0 + i < len; i++) {
		float t = i / (float)SAMPLE_RATE;
		float env = (t < 0.008f ? t / 0.008f : 1.0f) * exp(-decay * t);
		float v = 0;
		for (int h = 0; h < 4; h++) v += gain[h] * sin(2 * PI * freq * mult[h] * t);
		buf[s0 + i] += amp * env * v;
	}
}

// A soft, rounder note (used for the bass line and the "stop" effect)
void addSoft(float* buf, int len, float start, float freq, float dur, float amp) {
	int s0 = (int)(start * SAMPLE_RATE), n = (int)(dur * SAMPLE_RATE);
	for (int i = 0; i < n && s0 + i < len; i++) {
		float t = i / (float)SAMPLE_RATE;
		float env = (t < 0.02f ? t / 0.02f : 1.0f) * exp(-2.2f * t);
		buf[s0 + i] += amp * env * (sin(2 * PI * freq * t) + 0.3f * sin(4 * PI * freq * t));
	}
}

// A short burst of bright noise = one shake of sleigh bells
void addJingle(float* buf, int len, float start, float amp) {
	int s0 = (int)(start * SAMPLE_RATE), n = (int)(0.12f * SAMPLE_RATE);
	float prev = 0;
	for (int i = 0; i < n && s0 + i < len; i++) {
		float t = i / (float)SAMPLE_RATE;
		float r = noise();
		buf[s0 + i] += amp * (r - prev) * exp(-30 * t) * (0.6f + 0.4f * sin(2 * PI * 6200 * t));
		prev = r;
	}
}

void write16(FILE* f, unsigned int v) { fputc(v & 0xFF, f); fputc((v >> 8) & 0xFF, f); }
void write32(FILE* f, unsigned int v) { write16(f, v & 0xFFFF); write16(f, v >> 16); }

// Normalises the samples and saves them as a 16-bit mono .wav file
void saveWav(const char* file, float* buf, int len, float peak) {
	char path[MAX_PATH];
	sprintf(path, "%s%s", soundDir, file);
	float maxV = 0.000001f;
	for (int i = 0; i < len; i++) if (fabs(buf[i]) > maxV) maxV = (float)fabs(buf[i]);
	FILE* f = fopen(path, "wb");
	if (!f) return;
	fwrite("RIFF", 1, 4, f); write32(f, 36 + len * 2); fwrite("WAVE", 1, 4, f);
	fwrite("fmt ", 1, 4, f); write32(f, 16); write16(f, 1); write16(f, 1);   // PCM, mono
	write32(f, SAMPLE_RATE); write32(f, SAMPLE_RATE * 2); write16(f, 2); write16(f, 16);
	fwrite("data", 1, 4, f); write32(f, len * 2);
	for (int i = 0; i < len; i++) write16(f, (unsigned int)(short)(buf[i] / maxV * peak * 32767));
	fclose(f);
}

float* newSoundBuffer(float seconds, int& len) {
	len = (int)(seconds * SAMPLE_RATE);
	float* buf = new float[len];
	for (int i = 0; i < len; i++) buf[i] = 0;
	return buf;
}

void createSounds() {
	GetTempPathA(MAX_PATH, soundDir);
	strcat(soundDir, "ChristmasMarketSounds\\");
	CreateDirectoryA(soundDir, NULL);
	int len;

	// --- background music: "Jingle Bells" (J. Pierpont, 1857, public domain) ---
	const int E = 76, G = 79, C = 72, D = 74, F = 77;
	const int notes[] = {
		E, E, E, E, E, E, E, G, C, D, E,
		F, F, F, F, F, E, E, E, E, E, D, D, E, D, G,
		E, E, E, E, E, E, E, G, C, D, E,
		F, F, F, F, F, E, E, E, E, G, G, F, D, C };
	const float beats[] = {
		1, 1, 2, 1, 1, 2, 1, 1, 1.5f, 0.5f, 4,
		1, 1, 1.5f, 0.5f, 1, 1, 1, 0.5f, 0.5f, 1, 1, 1, 1, 2, 2,
		1, 1, 2, 1, 1, 2, 1, 1, 1.5f, 0.5f, 4,
		1, 1, 1.5f, 0.5f, 1, 1, 1, 0.5f, 0.5f, 1, 1, 1, 1, 4 };
	const int noteCount = sizeof(notes) / sizeof(notes[0]);
	const float beat = 0.3f;                                      // seconds per beat
	float totalBeats = 0;
	for (int i = 0; i < noteCount; i++) totalBeats += beats[i];

	float* music = newSoundBuffer(totalBeats * beat + 0.1f, len);
	float t = 0;
	for (int i = 0; i < noteCount; i++) {                         // melody
		float d = beats[i] * beat + 0.4f;
		addBell(music, len, t, midiToFreq(notes[i]), d < 1.2f ? d : 1.2f, 0.35f, 3.5f);
		t += beats[i] * beat;
	}
	const int bassRoot[16] = { 48, 48, 48, 48, 53, 48, 50, 55, 48, 48, 48, 48, 53, 48, 55, 48 };
	for (int bar = 0; bar < 16; bar++) {                          // bass: root + fifth per bar
		addSoft(music, len, bar * 4 * beat, midiToFreq(bassRoot[bar]), 2 * beat, 0.35f);
		addSoft(music, len, bar * 4 * beat + 2 * beat, midiToFreq(bassRoot[bar] + 7), 2 * beat, 0.28f);
	}
	for (int k = 0; k < (int)totalBeats; k++) {                   // sleigh bells on every beat
		addJingle(music, len, k * beat, k % 2 == 0 ? 0.25f : 0.15f);
		addJingle(music, len, k * beat + beat / 2, 0.08f);
	}
	saveWav("music.wav", music, len, 0.7f);
	delete[] music;

	// --- effect 1: animations start (rising chime + bells) ---
	float* fx = newSoundBuffer(1.3f, len);
	const int up[5] = { 72, 76, 79, 84, 88 };
	for (int i = 0; i < 5; i++) addBell(fx, len, i * 0.08f, midiToFreq(up[i]), 0.9f, 0.4f, 4);
	for (int k = 0; k < 6; k++) addJingle(fx, len, 0.05f + k * 0.07f, 0.3f);
	saveWav("anim_start.wav", fx, len, 0.85f);
	delete[] fx;

	// --- effect 2: animations stop (falling soft notes) ---
	fx = newSoundBuffer(1.2f, len);
	const int down[4] = { 79, 76, 72, 67 };
	for (int i = 0; i < 4; i++) addSoft(fx, len, i * 0.12f, midiToFreq(down[i]), 0.7f, 0.5f);
	saveWav("anim_stop.wav", fx, len, 0.85f);
	delete[] fx;

	// --- effect 3: camera view switch (whoosh + high ding) ---
	fx = newSoundBuffer(0.7f, len);
	int whooshLen = (int)(0.35f * SAMPLE_RATE);
	float lp = 0;
	for (int i = 0; i < whooshLen; i++) {
		float p = i / (float)whooshLen;
		lp += (0.02f + 0.25f * p) * (noise() - lp);               // sweeping low-pass filter
		fx[i] += 0.9f * lp * sin(PI * p);
	}
	addBell(fx, len, 0.3f, midiToFreq(93), 0.4f, 0.25f, 8);
	saveWav("view_switch.wav", fx, len, 0.85f);
	delete[] fx;
}

void soundPath(char* out, const char* file) { sprintf(out, "%s%s", soundDir, file); }

void startMusic() {
	char path[MAX_PATH], cmd[MAX_PATH + 64];
	soundPath(path, "music.wav");
	sprintf(cmd, "open \"%s\" type mpegvideo alias bgm", path);
	if (mciSendStringA(cmd, NULL, 0, NULL) == 0) {
		mciSendStringA("setaudio bgm volume to 400", NULL, 0, NULL);
		mciSendStringA("play bgm repeat", NULL, 0, NULL);
	}
}

void playEffect(const char* file) {
	char path[MAX_PATH];
	soundPath(path, file);
	PlaySoundA(path, NULL, SND_FILENAME | SND_ASYNC | SND_NODEFAULT);
}

void stopAllSound() {
	mciSendStringA("close bgm", NULL, 0, NULL);
	PlaySoundA(NULL, NULL, 0);
}

// ============================================================================
// 4. STATE: CAMERA, VISITOR, OBSTACLES, SNOW, SKY
// ============================================================================

// ---------- camera: position + yaw (left/right) + pitch (up/down) in degrees ----------
struct Camera { float x, y, z, yaw, pitch; };
Camera cam;
enum ViewMode { VIEW_FREE, VIEW_FRONT, VIEW_SIDE, VIEW_TOP, VIEW_FOLLOW };
int viewMode = VIEW_FRONT;
float followDist = 11.0f;

void setCamera(float x, float y, float z, float yaw, float pitch) {
	cam.x = x; cam.y = y; cam.z = z; cam.yaw = yaw; cam.pitch = pitch;
}
void setFrontView()  { setCamera(0, 11, 38, 0, -14);        viewMode = VIEW_FRONT; }
void setSideView()   { setCamera(18.5f, 13, 0, -90, -24);   viewMode = VIEW_SIDE; }  // inside the square, in front of the right houses
void setTopView()    { setCamera(0, 52, 0, 0, -89.9f);      viewMode = VIEW_TOP; }
void setFollowView() { cam.pitch = -20; followDist = 11.0f; viewMode = VIEW_FOLLOW; }

// direction the camera looks at (from yaw & pitch); yaw = 0 looks towards -z
void cameraDirection(float& dx, float& dy, float& dz) {
	dx =  cos(toRad(cam.pitch)) * sin(toRad(cam.yaw));
	dy =  sin(toRad(cam.pitch));
	dz = -cos(toRad(cam.pitch)) * cos(toRad(cam.yaw));
}

// ---------- visitor (player) ----------
struct Visitor { float x, z, angle, walkPhase, swingAmount; bool moving; };
Visitor visitor;
const float VISITOR_RADIUS = 0.45f;
const float VISITOR_SPEED = 5.0f;

void resetVisitor() {
	visitor.x = 0; visitor.z = 18.5f;   // fixed start: at the entrance (front edge of the square)
	visitor.angle = 180;                // facing into the market (-z)
	visitor.walkPhase = 0; visitor.swingAmount = 0; visitor.moving = false;
}

// ---------- obstacles: axis-aligned rectangles on the ground the visitor cannot enter ----------
struct Rect2D { float x0, x1, z0, z1; };
Rect2D obstacles[32];
int obstacleCount = 0;

void addObstacle(float cx, float cz, float halfX, float halfZ) {
	Rect2D r = { cx - halfX, cx + halfX, cz - halfZ, cz + halfZ };
	obstacles[obstacleCount++] = r;
}

bool isBlocked(float x, float z) {
	if (fabs(x) > WALK_LIMIT || fabs(z) > WALK_LIMIT) return true;   // cannot leave the square
	for (int i = 0; i < obstacleCount; i++) {
		const Rect2D& o = obstacles[i];
		if (x > o.x0 - VISITOR_RADIUS && x < o.x1 + VISITOR_RADIUS &&
		    z > o.z0 - VISITOR_RADIUS && z < o.z1 + VISITOR_RADIUS) return true;
	}
	return false;
}

void setupObstacles() {
	obstacleCount = 0;
	addObstacle(TREE_X, TREE_Z, 3.2f, 3.2f);
	addObstacle(CAROUSEL_X, CAROUSEL_Z, 4.3f, 4.3f);
	addObstacle(PYRAMID_X, PYRAMID_Z, 2.0f, 2.0f);
	for (int i = 0; i < 3; i++) addObstacle(stalls[i].x, stalls[i].z, 2.3f, 2.85f); // stalls are turned 90 deg
	addObstacle(SNOWMAN_X, SNOWMAN_Z, 1.5f, 1.5f);
	addObstacle(SLEIGH_X, SLEIGH_Z, 1.0f, 1.9f);
	for (int i = 0; i < LAMP_COUNT; i++) addObstacle(lampX[i], lampZ[i], 0.35f, 0.35f);
	for (int i = 0; i < PILE_COUNT; i++) addObstacle(pileX[i], pileZ[i], 1.3f, 1.1f);
}

// ---------- snow ----------
const int SNOW_COUNT = 2500;
struct Flake { float x, y, z, speed, drift; };
Flake snow[SNOW_COUNT];

void resetFlake(Flake& f, bool anyHeight) {
	f.x = frand(-28, 28);
	f.z = frand(-28, 28);
	f.y = anyHeight ? frand(0, 30) : frand(28, 32);   // new flakes start at the top
	f.speed = frand(1.2f, 2.6f);
	f.drift = frand(0, 2 * PI);
}

// ---------- stars ----------
const int STAR_COUNT = 600;
float starPos[STAR_COUNT][4];   // x, y, z, brightness

void setupSky() {
	for (int i = 0; i < STAR_COUNT; i++) {
		float a = frand(0, 2 * PI), e = frand(0.12f, 1.45f), R = 180;
		starPos[i][0] = R * cos(e) * cos(a);
		starPos[i][1] = R * sin(e);
		starPos[i][2] = R * cos(e) * sin(a);
		starPos[i][3] = frand(0.4f, 1.0f);
	}
}

// ============================================================================
// 5. MODELS
// ============================================================================

// ---------------------------------------------------------------- ground ----
void drawGround() {
	// snowy base slab under everything (CUBE)
	glColor3f(0.62f, 0.65f, 0.75f);
	drawBox(0, -0.26f, 0, 64, 0.5f, 64);

	// cobblestone tiles of the market square, slightly inset so the gaps look like grout.
	// Small 1x1 quads also let the lamp lights make nice pools of light on the ground.
	glNormal3f(0, 1, 0);
	glBegin(GL_QUADS);
	for (int i = -20; i < 20; i++) {
		for (int j = -20; j < 20; j++) {
			float v = hash2(i, j) * 0.08f;
			float c = ((i + j) & 1) ? 0.0f : 0.04f;
			glColor3f(0.80f + v + c, 0.82f + v + c, 0.90f + v * 0.6f + c);
			float g = 0.04f;
			glVertex3f(i + g, 0.0f, j + g);
			glVertex3f(i + g, 0.0f, j + 1 - g);
			glVertex3f(i + 1 - g, 0.0f, j + 1 - g);
			glVertex3f(i + 1 - g, 0.0f, j + g);
		}
	}
	glEnd();

	// snow piles (scaled SPHERES)
	glColor3f(0.95f, 0.96f, 1.0f);
	for (int i = 0; i < PILE_COUNT; i++) drawEllipsoid(pileX[i], 0, pileZ[i], 1.3f, 0.6f, 1.1f);
}

// ------------------------------------------------------ boundary houses ----
// One house front. Base centre on the origin, front faces +z.
// CUBES: body, timber beams, windows, door, chimney.  CONE (4 slices): pyramid roof.
void drawHouse(float w, float h, float d, const float* body, const float* roof, int seed) {
	glColor3fv(body);
	drawBox(0, h / 2, 0, w, h, d);

	// half-timbered beams
	glColor3f(0.30f, 0.18f, 0.10f);
	drawBox(0, h * 0.45f, d / 2 + 0.03f, w, 0.18f, 0.08f);
	drawBox(-w / 2 + 0.1f, h / 2, d / 2 + 0.03f, 0.18f, h, 0.08f);
	drawBox( w / 2 - 0.1f, h / 2, d / 2 + 0.03f, 0.18f, h, 0.08f);

	// roof: a 4-sided cone rotated 45 degrees is a square pyramid
	glColor3fv(roof);
	glPushMatrix();
	glTranslatef(0, h, 0);
	glRotatef(-90, 1, 0, 0);
	glScalef((w / 2 + 0.2f) / 0.7071f, (d / 2 + 0.2f) / 0.7071f, 1);
	glRotatef(45, 0, 0, 1);
	glutSolidCone(1.0, 3.2, 4, 1);
	glPopMatrix();

	// chimney on every other house
	if (seed % 2 == 0) {
		glColor3f(0.55f, 0.25f, 0.20f);
		drawBox(w * 0.25f, h + 1.6f, 0, 0.6f, 1.8f, 0.6f);
	}

	// door
	glColor3f(0.30f, 0.16f, 0.08f);
	drawBox(0, 1.1f, d / 2 + 0.04f, 1.3f, 2.2f, 0.1f);

	// windows: lit ones glow warm yellow, a few are dark
	float rowsY[3] = { h * 0.22f, h * 0.62f, h * 0.82f };
	for (int r = 0; r < 3; r++) {
		for (int c = -1; c <= 1; c++) {
			if (r == 0 && c == 0) continue;               // that's where the door is
			float wx = c * w * 0.3f, wy = rowsY[r];
			bool lit = hash2(seed * 7 + r, c + 3) > 0.25f;
			if (lit) { glowBegin(); glColor3f(1.0f, 0.82f, 0.45f); }
			else     { glColor3f(0.15f, 0.16f, 0.25f); }
			drawBox(wx, wy, d / 2 + 0.04f, 1.0f, 1.2f, 0.1f);
			if (lit) glowEnd();
			glColor3f(0.30f, 0.18f, 0.10f);                // window cross
			drawBox(wx, wy, d / 2 + 0.1f, 1.0f, 0.08f, 0.04f);
			drawBox(wx, wy, d / 2 + 0.1f, 0.08f, 1.2f, 0.04f);
		}
	}
}

// Front fence (the 4th side, with an entrance gap in the middle)
// CYLINDER posts, SPHERE caps, CUBE rails and gate pillars, CONE pillar tops.
void drawFence() {
	const float fz = 20.3f;
	for (int side = -1; side <= 1; side += 2) {
		for (int k = 0; k <= 10; k++) {
			float x = side * (3.1f + k * 1.65f);
			glColor3f(0.35f, 0.22f, 0.12f);
			drawCylinder(x, 0, fz, 0.1f, 0.1f, 1.2f, 10);
			glColor3f(0.95f, 0.96f, 1.0f);
			drawSphere(x, 1.25f, fz, 0.13f);            // snow cap
		}
		float len = 16.5f;                             // rails from x = 3.1 to 19.6
		float cx = side * (3.1f + len / 2);
		glColor3f(0.40f, 0.26f, 0.14f);
		drawBox(cx, 0.45f, fz, len, 0.12f, 0.08f);
		drawBox(cx, 0.95f, fz, len, 0.12f, 0.08f);
		glColor3f(0.95f, 0.96f, 1.0f);
		drawBox(cx, 1.03f, fz, len, 0.05f, 0.12f);     // snow on top rail

		// gate pillar + lantern
		float gx = side * 2.4f;
		glColor3f(0.55f, 0.50f, 0.50f);
		drawBox(gx, 1.1f, fz, 0.7f, 2.2f, 0.7f);
		glColor3f(0.30f, 0.30f, 0.35f);
		drawCone(gx, 2.2f, fz, 0.5f, 0.6f, 4);
		glowBegin();
		glColor3f(1.0f, 0.8f, 0.4f);
		drawSphere(gx, 2.95f, fz, 0.16f);
		glowEnd();
	}
}

void drawBoundaries() {
	const float bodies[6][3] = {
		{ 0.86f, 0.72f, 0.55f }, { 0.80f, 0.55f, 0.45f }, { 0.92f, 0.86f, 0.70f },
		{ 0.62f, 0.70f, 0.78f }, { 0.85f, 0.78f, 0.60f }, { 0.70f, 0.52f, 0.42f } };
	const float roofs[3][3] = {
		{ 0.45f, 0.18f, 0.15f }, { 0.30f, 0.22f, 0.20f }, { 0.25f, 0.28f, 0.35f } };
	const float heights[5] = { 9.5f, 11.5f, 8.5f, 10.5f, 12.0f };

	for (int i = 0; i < 5; i++) {
		float p = -15.6f + 7.8f * i;

		// back side (behind the tree), fronts face +z
		glPushMatrix();
		glTranslatef(p, 0, -23.0f);
		drawHouse(7.4f, heights[i], 5, bodies[i % 6], roofs[i % 3], i);
		glPopMatrix();

		// left side, fronts face +x
		glPushMatrix();
		glTranslatef(-23.0f, 0, p);
		glRotatef(90, 0, 1, 0);
		drawHouse(7.4f, heights[(i + 2) % 5], 5, bodies[(i + 2) % 6], roofs[(i + 1) % 3], i + 5);
		glPopMatrix();

		// right side, fronts face -x
		glPushMatrix();
		glTranslatef(23.0f, 0, p);
		glRotatef(-90, 0, 1, 0);
		drawHouse(7.4f, heights[(i + 4) % 5], 5, bodies[(i + 4) % 6], roofs[(i + 2) % 3], i + 10);
		glPopMatrix();
	}
	drawFence();
}

// ------------------------------------------------------- Christmas tree ----
// CYLINDERS+DISKS (tub, trunk), CONES (4 branch layers), TORI (garlands),
// SPHERES (ornaments, lights, star centre), CONES (star points), CUBES (gifts).
// Animation: star spins (rotation) and pulses (scaling), ornaments change colour.
void drawChristmasTree() {
	glPushMatrix();
	glTranslatef(TREE_X, 0, TREE_Z);

	glColor3f(0.55f, 0.15f, 0.12f);
	drawCylinder(0, 0, 0, 1.0f, 1.2f, 0.8f, 20);          // wooden tub
	glColor3f(0.90f, 0.75f, 0.30f);
	drawRing(0, 0.6f, 0, 0.05f, 1.13f);                    // tub hoop
	glColor3f(0.40f, 0.25f, 0.12f);
	drawCylinder(0, 0.8f, 0, 0.35f, 0.3f, 0.8f, 12);      // trunk

	float yb[4] = { 1.4f, 2.8f, 4.1f, 5.3f };   // bottom of each layer
	float R[4]  = { 3.1f, 2.6f, 2.0f, 1.4f };   // radius of each layer
	float H[4]  = { 2.9f, 2.6f, 2.3f, 2.1f };   // height of each layer

	for (int k = 0; k < 4; k++) {
		glColor3f(0.08f, 0.36f + 0.05f * k, 0.16f);
		drawCone(0, yb[k], 0, R[k], H[k], 24);
		glColor3f(1.0f, 0.85f, 0.30f);
		drawRing(0, yb[k] + 0.15f, 0, 0.05f, R[k] * 0.93f, 6, 30);   // gold garland
	}

	// ornaments: shiny baubles (lit) on the lower row, small glowing lights higher up
	for (int k = 0; k < 4; k++) {
		int n = 9 - k;
		for (int m = 0; m < n; m++) {
			float a = toRad(360.0f / n * m + k * 20);
			float t = 0.15f;
			float baubleRad = R[k] * (1 - t) + 0.06f;
			paletteColor(animTime * 1.5f + m * 0.9f + k * 2);
			drawSphere(baubleRad * cos(a), yb[k] + t * H[k], baubleRad * sin(a), 0.14f);

			float a2 = a + PI / n;
			float t2 = 0.5f;
			float lightRad = R[k] * (1 - t2) + 0.04f;
			glowBegin();
			paletteColor(animTime * 2.5f + m * 1.7f + k + 3);
			drawSphere(lightRad * cos(a2), yb[k] + t2 * H[k], lightRad * sin(a2), 0.07f);
			glowEnd();
		}
	}

	// star on top: spins and pulses
	glPushMatrix();
	glTranslatef(0, 7.65f, 0);
	glRotatef(animTime * 90, 0, 1, 0);
	float s = 1.0f + 0.15f * sin(animTime * 4);
	glScalef(s, s, s);
	glowBegin();
	glColor3f(1.0f, 0.88f, 0.30f);
	glutSolidSphere(0.22, 12, 12);
	for (int p = 0; p < 5; p++) {
		glPushMatrix();
		glRotatef(72.0f * p, 0, 0, 1);
		glRotatef(-90, 1, 0, 0);
		glutSolidCone(0.18, 0.65, 8, 1);
		glPopMatrix();
	}
	glowEnd();
	glPopMatrix();

	// gifts under the tree
	float ga[3] = { 40, 160, 280 };
	for (int i = 0; i < 3; i++) {
		glPushMatrix();
		glTranslatef(2.0f * cos(toRad(ga[i])), 0, 2.0f * sin(toRad(ga[i])));
		glRotatef(ga[i], 0, 1, 0);
		if (i == 0) drawGift(0.7f, 0.8f, 0.1f, 0.1f, 1.0f, 0.85f, 0.3f);
		if (i == 1) drawGift(0.55f, 0.15f, 0.3f, 0.8f, 0.95f, 0.95f, 0.95f);
		if (i == 2) drawGift(0.6f, 0.1f, 0.55f, 0.25f, 0.9f, 0.1f, 0.1f);
		glPopMatrix();
	}
	glPopMatrix();
}

// ------------------------------------------------------------ carousel ----
// Red/white striped cone roof (custom triangles) with a DISK underneath.
void drawStripedCone(float r, float h, int segments) {
	float slant = sqrt(r * r + h * h);
	glBegin(GL_TRIANGLES);
	for (int s = 0; s < segments; s++) {
		float a0 = 2 * PI * s / segments, a1 = 2 * PI * (s + 1) / segments, am = (a0 + a1) / 2;
		if (s % 2 == 0) glColor3f(0.80f, 0.10f, 0.15f); else glColor3f(0.97f, 0.95f, 0.90f);
		glNormal3f(h * cos(am) / slant, r / slant, h * sin(am) / slant);
		glVertex3f(0, h, 0);
		glNormal3f(h * cos(a1) / slant, r / slant, h * sin(a1) / slant);
		glVertex3f(r * cos(a1), 0, r * sin(a1));
		glNormal3f(h * cos(a0) / slant, r / slant, h * sin(a0) / slant);
		glVertex3f(r * cos(a0), 0, r * sin(a0));
	}
	glEnd();
	glColor3f(0.95f, 0.85f, 0.55f);
	glPushMatrix();
	glRotatef(90, 1, 0, 0);
	gluDisk(quad, 0, r, segments, 1);
	glPopMatrix();
}

// One carousel horse. Body along +z, centred on the origin (the pole goes through it).
// SPHERES (body, head, hooves), CYLINDERS (neck, legs), CONES (ears, tail), CUBE (saddle).
void drawHorse(int i) {
	const float colors[6][3] = {
		{ 0.95f, 0.93f, 0.88f }, { 0.55f, 0.33f, 0.18f }, { 0.60f, 0.60f, 0.65f },
		{ 0.18f, 0.15f, 0.15f }, { 0.92f, 0.82f, 0.62f }, { 0.80f, 0.78f, 0.82f } };
	glColor3fv(colors[i % 6]);
	drawEllipsoid(0, 0, 0, 0.28f, 0.30f, 0.70f);                         // body
	drawCylinderBetween(0, 0.10f, 0.45f, 0, 0.62f, 0.78f, 0.13f);        // neck
	drawEllipsoid(0, 0.70f, 0.95f, 0.14f, 0.15f, 0.30f);                 // head
	drawCylinderBetween( 0.14f, -0.12f,  0.42f,  0.14f, -0.62f,  0.78f, 0.055f); // legs
	drawCylinderBetween(-0.14f, -0.12f,  0.42f, -0.14f, -0.70f,  0.55f, 0.055f);
	drawCylinderBetween( 0.14f, -0.12f, -0.42f,  0.14f, -0.72f, -0.70f, 0.055f);
	drawCylinderBetween(-0.14f, -0.12f, -0.42f, -0.14f, -0.66f, -0.85f, 0.055f);
	drawCone( 0.06f, 0.82f, 0.88f, 0.04f, 0.14f, 6);                     // ears
	drawCone(-0.06f, 0.82f, 0.88f, 0.04f, 0.14f, 6);

	glColor3f(0.20f, 0.15f, 0.12f);                                       // hooves
	drawSphere( 0.14f, -0.62f,  0.78f, 0.07f);
	drawSphere(-0.14f, -0.70f,  0.55f, 0.07f);
	drawSphere( 0.14f, -0.72f, -0.70f, 0.07f);
	drawSphere(-0.14f, -0.66f, -0.85f, 0.07f);

	if (i % 2 == 0) glColor3f(0.95f, 0.78f, 0.30f); else glColor3f(0.97f, 0.97f, 0.97f);
	for (int m = 0; m < 3; m++) drawSphere(0, 0.40f + m * 0.14f, 0.58f + m * 0.07f, 0.08f); // mane
	glPushMatrix();                                                       // tail
	glTranslatef(0, 0.05f, -0.65f);
	glRotatef(143, 1, 0, 0);
	glutSolidCone(0.08, 0.6, 8, 1);
	glPopMatrix();

	glColor3f(0.70f, 0.10f, 0.15f);                                       // saddle
	drawBox(0, 0.30f, -0.05f, 0.40f, 0.10f, 0.45f);
}

// Hierarchy: base (static) -> platform (rotates) -> poles + seats (go round with
// the platform AND bob up/down on their own).
void drawCarousel() {
	glPushMatrix();
	glTranslatef(CAROUSEL_X, 0, CAROUSEL_Z);

	glColor3f(0.55f, 0.50f, 0.55f);
	drawCylinder(0, 0, 0, 4.1f, 4.1f, 0.3f, 36);                        // static stone base

	glPushMatrix();
	glRotatef(animTime * 35, 0, 1, 0);                                  // ROTATING PLATFORM

	glColor3f(0.75f, 0.12f, 0.15f);
	drawCylinder(0, 0.3f, 0, 3.8f, 3.8f, 0.25f, 36);                    // platform
	glColor3f(0.95f, 0.80f, 0.30f);
	drawRing(0, 0.55f, 0, 0.07f, 3.8f, 8, 48);                          // gold rim
	glColor3f(0.95f, 0.92f, 0.85f);
	drawCylinder(0, 0.55f, 0, 0.55f, 0.55f, 4.6f, 24);                  // centre column
	glColor3f(0.90f, 0.75f, 0.30f);
	drawRing(0, 1.5f, 0, 0.06f, 0.58f);
	drawRing(0, 4.0f, 0, 0.06f, 0.58f);

	glColor3f(0.95f, 0.85f, 0.55f);
	drawCylinder(0, 5.15f, 0, 4.2f, 4.2f, 0.55f, 36);                   // canopy band
	glPushMatrix();
	glTranslatef(0, 5.7f, 0);
	drawStripedCone(4.5f, 2.2f, 16);                                     // striped roof
	glPopMatrix();
	glColor3f(0.95f, 0.80f, 0.30f);
	drawSphere(0, 7.95f, 0, 0.25f);                                      // finial
	glColor3f(0.80f, 0.10f, 0.15f);
	drawCone(0, 8.15f, 0, 0.12f, 0.6f, 8);

	// light bulbs around the canopy: chasing colours (colour change)
	glowBegin();
	for (int b = 0; b < 20; b++) {
		float a = toRad(18.0f * b);
		if ((b + (int)(animTime * 3)) % 2 == 0) glColor3f(1.0f, 0.9f, 0.5f);
		else glColor3f(1.0f, 0.3f, 0.3f);
		drawSphere(4.25f * cos(a), 5.42f, 4.25f * sin(a), 0.09f);
	}
	glowEnd();

	// SEATS: 6 horses on brass poles
	for (int i = 0; i < 6; i++) {
		glPushMatrix();
		glRotatef(i * 60.0f, 0, 1, 0);                                   // place around the platform
		glColor3f(0.95f, 0.80f, 0.30f);
		drawCylinder(2.8f, 0.55f, 0, 0.06f, 0.06f, 4.6f, 8);             // brass pole
		float bob = 0.4f * sin(animTime * 2.5f + i * 1.05f);             // up & down (translation)
		glPushMatrix();
		glTranslatef(2.8f, 2.0f + bob, 0);
		glRotatef(180, 0, 1, 0);                                         // face the direction of travel
		drawHorse(i);
		glPopMatrix();
		glPopMatrix();
	}
	glPopMatrix();   // end of rotating platform
	glPopMatrix();
}

// ---------------------------------------------------- Christmas pyramid ----
// Traditional wooden pyramid: hexagonal tiers with figures turn around the
// centre shaft, driven by the propeller on top.  Animation: rotation (tiers +
// propeller) and flickering candle flames (scaling).
void drawPyramid() {
	glPushMatrix();
	glTranslatef(PYRAMID_X, 0, PYRAMID_Z);

	glColor3f(0.45f, 0.28f, 0.15f);
	drawCylinder(0, 0, 0, 1.95f, 1.95f, 0.25f, 6);                      // hexagonal base

	// fixed frame: 6 posts with candles, top ring
	for (int p = 0; p < 6; p++) {
		float a = toRad(60.0f * p + 30);
		float px = 1.7f * cos(a), pz = 1.7f * sin(a);
		glColor3f(0.55f, 0.35f, 0.18f);
		drawCylinder(px, 0.25f, pz, 0.06f, 0.06f, 4.1f, 8);
		glColor3f(0.96f, 0.93f, 0.82f);
		drawCylinder(px, 4.35f, pz, 0.07f, 0.07f, 0.35f, 8);             // candle
		float flick = 1.0f + 0.3f * sin(animTime * 13 + p * 2.0f);
		glowBegin();
		glColor3f(1.0f, 0.75f + 0.1f * sin(animTime * 7 + p), 0.2f);
		glPushMatrix();
		glTranslatef(px, 4.72f, pz);
		glScalef(1, flick, 1);                                            // flame flicker (scaling)
		drawCone(0, 0, 0, 0.06f, 0.2f, 8);
		glPopMatrix();
		glowEnd();
	}
	glColor3f(0.55f, 0.35f, 0.18f);
	glPushMatrix();
	glTranslatef(0, 4.35f, 0);
	glRotatef(90, 1, 0, 0);
	glRotatef(30, 0, 0, 1);
	glutSolidTorus(0.06, 1.7, 6, 6);                                     // hexagonal top ring
	glPopMatrix();

	// rotating part
	glPushMatrix();
	glRotatef(animTime * 40, 0, 1, 0);
	glColor3f(0.60f, 0.40f, 0.20f);
	drawCylinder(0, 0.25f, 0, 0.07f, 0.07f, 5.4f, 8);                   // shaft

	float ty[3] = { 0.7f, 2.1f, 3.4f }, tr[3] = { 1.45f, 1.15f, 0.85f };
	for (int t = 0; t < 3; t++) {
		glColor3f(0.62f, 0.42f, 0.22f);
		drawCylinder(0, ty[t], 0, tr[t], tr[t], 0.12f, 6);              // tier plates
	}
	// tier 1: villagers
	const float robe[6][3] = {
		{ 0.7f, 0.1f, 0.1f }, { 0.1f, 0.3f, 0.6f }, { 0.2f, 0.5f, 0.2f },
		{ 0.6f, 0.4f, 0.1f }, { 0.5f, 0.1f, 0.5f }, { 0.3f, 0.3f, 0.3f } };
	for (int f = 0; f < 6; f++) {
		float a = toRad(60.0f * f);
		float fx = 1.05f * cos(a), fz = 1.05f * sin(a);
		glColor3fv(robe[f]);
		drawCone(fx, 0.82f, fz, 0.17f, 0.55f, 10);
		glColor3f(1.0f, 0.82f, 0.68f);
		drawSphere(fx, 1.33f, fz, 0.1f);
	}
	// tier 2: little trees
	for (int f = 0; f < 5; f++) {
		float a = toRad(72.0f * f);
		glColor3f(0.1f, 0.45f, 0.2f);
		drawCone(0.8f * cos(a), 2.22f, 0.8f * sin(a), 0.22f, 0.6f, 10);
	}
	// tier 3: angels with wings
	for (int f = 0; f < 3; f++) {
		float a = toRad(120.0f * f);
		float fx = 0.5f * cos(a), fz = 0.5f * sin(a);
		glColor3f(0.97f, 0.97f, 0.97f);
		drawCone(fx, 3.52f, fz, 0.14f, 0.5f, 10);
		glColor3f(1.0f, 0.82f, 0.68f);
		drawSphere(fx, 4.0f, fz, 0.08f);
		glColor3f(0.95f, 0.8f, 0.3f);
		drawEllipsoid(fx - 0.1f * sin(a), 3.8f, fz + 0.1f * cos(a), 0.04f, 0.15f, 0.04f);
		drawEllipsoid(fx + 0.1f * sin(a), 3.8f, fz - 0.1f * cos(a), 0.04f, 0.15f, 0.04f);
	}
	// propeller on top
	glColor3f(0.85f, 0.65f, 0.30f);
	drawSphere(0, 5.65f, 0, 0.14f);
	for (int b = 0; b < 8; b++) {
		glPushMatrix();
		glTranslatef(0, 5.65f, 0);
		glRotatef(45.0f * b, 0, 1, 0);
		glTranslatef(0.75f, 0, 0);
		glRotatef(25, 1, 0, 0);
		glColor3f(0.75f, 0.55f, 0.30f);
		drawBox(0, 0, 0, 1.1f, 0.04f, 0.32f);
		glPopMatrix();
	}
	glPopMatrix();
	glPopMatrix();
}

// -------------------------------------------------------- market stalls ----
// Small decorations used by the stalls
void drawHeart(float x, float y, float z) {
	glColor3f(0.55f, 0.30f, 0.12f);
	drawEllipsoid(x - 0.11f, y + 0.05f, z, 0.15f, 0.15f, 0.05f);
	drawEllipsoid(x + 0.11f, y + 0.05f, z, 0.15f, 0.15f, 0.05f);
	glPushMatrix();
	glTranslatef(x, y + 0.02f, z);
	glScalef(1, 1, 0.25f);
	glRotatef(90, 1, 0, 0);                    // cone points down
	glutSolidCone(0.25, 0.32, 12, 1);
	glPopMatrix();
	glColor3f(0.8f, 0.1f, 0.1f);
	drawCylinderBetween(x, y + 0.15f, z, x, y + 0.55f, z, 0.012f, 4); // ribbon to hang it
}

// One stall. Base centre on the origin, the open (counter) side faces +z.
// type 0 = gingerbread (sign swings), 1 = mulled wine (teapot pours + steam),
// type 2 = ornaments (baubles pulse and change colour).
void drawStall(int type) {
	const float W = STALL_W, D = STALL_D;
	const float roofCol[3][3] = { { 0.70f, 0.12f, 0.12f }, { 0.12f, 0.45f, 0.22f }, { 0.15f, 0.25f, 0.60f } };
	const float wallCol[3][3] = { { 0.55f, 0.35f, 0.20f }, { 0.50f, 0.30f, 0.18f }, { 0.60f, 0.40f, 0.22f } };
	const char* names[3] = { "GINGERBREAD", "MULLED WINE", "ORNAMENTS" };

	float hd = D / 2 + 0.4f;                   // half depth of the roof incl. overhang
	float slope = 22.0f;
	float ye = 3.05f;                          // height of the eaves
	float yr = ye + hd * tan(toRad(slope));    // height of the ridge
	float L = hd / cos(toRad(slope));          // length of one roof panel

	// floor & walls
	glColor3f(0.35f, 0.22f, 0.12f);
	drawBox(0, 0.1f, 0, W, 0.2f, D);
	glColor3fv(wallCol[type]);
	drawBox(0, 1.6f, -D / 2 + 0.1f, W, 3.0f, 0.2f);
	drawBox(-W / 2 + 0.1f, 1.6f, 0, 0.2f, 3.0f, D);
	drawBox( W / 2 - 0.1f, 1.6f, 0, 0.2f, 3.0f, D);

	// gable triangles that close the roof on both sides
	glBegin(GL_TRIANGLES);
	for (int s = -1; s <= 1; s += 2) {
		float gx = s * (W / 2 - 0.1f);
		glNormal3f((float)s, 0, 0);
		glVertex3f(gx, 3.1f, -D / 2);
		glVertex3f(gx, 3.1f, D / 2);
		glVertex3f(gx, yr - 0.05f, 0);
	}
	glEnd();

	// front posts (CYLINDERS)
	glColor3f(0.40f, 0.25f, 0.12f);
	drawCylinder(-W / 2 + 0.15f, 0.2f, D / 2 - 0.12f, 0.09f, 0.09f, 2.9f, 10);
	drawCylinder( W / 2 - 0.15f, 0.2f, D / 2 - 0.12f, 0.09f, 0.09f, 2.9f, 10);

	// counter and back shelf (CUBES)
	glColor3f(wallCol[type][0] * 0.85f, wallCol[type][1] * 0.85f, wallCol[type][2] * 0.85f);
	drawBox(0, 0.65f, D / 2 - 0.35f, W - 0.4f, 1.1f, 0.5f);
	glColor3f(0.75f, 0.60f, 0.40f);
	drawBox(0, 1.25f, D / 2 - 0.3f, W - 0.2f, 0.1f, 0.75f);             // counter top (y = 1.3)
	glColor3f(0.50f, 0.32f, 0.18f);
	drawBox(0, 1.9f, -D / 2 + 0.38f, W - 0.5f, 0.08f, 0.4f);            // shelf (y = 1.94)

	// gable roof: two tilted panels with snow on them
	for (int s = -1; s <= 1; s += 2) {
		glPushMatrix();
		glTranslatef(0, (ye + yr) / 2, s * hd / 2);
		glRotatef(s * slope, 1, 0, 0);
		glColor3fv(roofCol[type]);
		drawBox(0, 0, 0, W + 0.6f, 0.14f, L);
		glColor3f(0.95f, 0.96f, 1.0f);                       // snow along the ridge
		drawBox(0, 0.1f, -s * L * 0.275f, W + 0.5f, 0.07f, L * 0.45f);
		glPopMatrix();
	}

	// fairy lights along the front edge of the roof (colour chase)
	glowBegin();
	for (int b = 0; b < 9; b++) {
		float bx = -W / 2 + 0.3f + b * (W - 0.6f) / 8;
		if ((b + (int)(animTime * 4)) % 3 == 0) glColor3f(1.0f, 0.95f, 0.6f);
		else if ((b + (int)(animTime * 4)) % 3 == 1) glColor3f(1.0f, 0.3f, 0.3f);
		else glColor3f(0.4f, 1.0f, 0.4f);
		drawSphere(bx, ye - 0.12f, hd - 0.05f, 0.07f);
	}
	glowEnd();

	// two hanging lanterns at the front corners
	for (int s = -1; s <= 1; s += 2) {
		float lx = s * (W / 2 + 0.05f), lz = hd - 0.15f;
		glColor3f(0.15f, 0.12f, 0.10f);
		drawCylinderBetween(lx, 2.7f, lz, lx, 3.05f, lz, 0.015f, 4);
		drawCone(lx, 2.66f, lz, 0.14f, 0.12f, 8);
		glowBegin();
		glColor3f(1.0f, 0.70f, 0.30f);
		drawSphere(lx, 2.55f, lz, 0.13f);
		glowEnd();
	}

	// ---- goods on sale ----
	if (type == 0) {                                     // GINGERBREAD
		glColor3f(0.60f, 0.35f, 0.15f);
		for (int k = 0; k < 4; k++) {                    // pretzels (TORUS)
			glPushMatrix();
			glTranslatef(-1.65f + k * 1.1f, 1.45f, D / 2 - 0.3f);
			glRotatef(-60, 1, 0, 0);
			glutSolidTorus(0.05, 0.15, 8, 16);
			glPopMatrix();
		}
		for (int k = 0; k < 3; k++) {                    // cookie stacks (CYLINDER + icing)
			glColor3f(0.65f, 0.40f, 0.18f);
			drawCylinder(-1.1f + k * 1.1f, 1.3f, D / 2 - 0.05f, 0.17f, 0.17f, 0.15f, 14);
			glColor3f(0.98f, 0.98f, 0.98f);
			drawCylinder(-1.1f + k * 1.1f, 1.45f, D / 2 - 0.05f, 0.12f, 0.12f, 0.02f, 14);
		}
		for (int k = 0; k < 4; k++) drawHeart(-1.5f + k * 1.0f, 2.35f, -D / 2 + 0.26f);
	}
	else if (type == 1) {                                // MULLED WINE
		// pouring teapot (rotation)
		float tilt = 30.0f * (float)fabs(sin(animTime * 1.6f));
		glColor3f(0.75f, 0.75f, 0.80f);
		glPushMatrix();
		glTranslatef(-1.2f, 1.49f, D / 2 - 0.3f);
		glRotatef(-tilt, 0, 0, 1);
		glutSolidTeapot(0.25);
		glPopMatrix();
		glPushMatrix();
		glTranslatef(1.3f, 1.49f, D / 2 - 0.3f);
		glRotatef(180, 0, 1, 0);
		glutSolidTeapot(0.25);
		glPopMatrix();
		// mugs (CYLINDER + TORUS handle)
		for (int k = 0; k < 4; k++) {
			float mx = -0.55f + k * 0.42f;
			glColor3f(0.75f, 0.10f, 0.12f);
			drawCylinder(mx, 1.3f, D / 2 - 0.25f, 0.1f, 0.1f, 0.22f, 12);
			glPushMatrix();
			glTranslatef(mx + 0.11f, 1.41f, D / 2 - 0.25f);
			glutSolidTorus(0.02, 0.06, 6, 10);
			glPopMatrix();
		}
		// wine barrel in the back corner
		glColor3f(0.45f, 0.28f, 0.14f);
		drawCylinder(1.6f, 0.2f, -D / 2 + 0.75f, 0.5f, 0.5f, 1.0f, 20);
		glColor3f(0.25f, 0.25f, 0.28f);
		drawRing(1.6f, 0.35f, -D / 2 + 0.75f, 0.03f, 0.51f);
		drawRing(1.6f, 1.05f, -D / 2 + 0.75f, 0.03f, 0.51f);
		// steam from the pouring teapot (translation + scaling, transparent)
		glEnable(GL_BLEND);
		glDepthMask(GL_FALSE);
		for (int s = 0; s < 3; s++) {
			float ph = (float)fmod(animTime * 0.6f + s / 3.0f, 1.0f);
			glColor4f(0.95f, 0.95f, 1.0f, 0.5f * (1 - ph));
			drawSphere(-1.2f + 0.1f * sin(ph * 6), 1.8f + ph * 0.9f, D / 2 - 0.3f, 0.08f + ph * 0.18f);
		}
		glDepthMask(GL_TRUE);
		glDisable(GL_BLEND);
	}
	else {                                               // ORNAMENTS
		// baubles on the counter: pulse (scaling) and change colour
		for (int k = 0; k < 6; k++) {
			float s = 1.0f + 0.25f * sin(animTime * 3 + k);
			glPushMatrix();
			glTranslatef(-2.0f + k * 0.8f, 1.3f + 0.17f * s, D / 2 - 0.3f);
			glScalef(s, s, s);
			paletteColor(k + animTime * 0.7f);
			glutSolidSphere(0.17, 14, 14);
			glColor3f(0.9f, 0.8f, 0.4f);
			drawCylinder(0, 0.15f, 0, 0.04f, 0.04f, 0.06f, 8);
			glPopMatrix();
		}
		// mini trees on the shelf
		for (int k = 0; k < 3; k++) {
			float tx = -1.4f + k * 1.4f;
			glColor3f(0.1f, 0.45f, 0.2f);
			drawCone(tx, 1.94f, -D / 2 + 0.38f, 0.2f, 0.6f, 12);
			glColor3f(1.0f, 0.85f, 0.3f);
			drawSphere(tx, 2.56f, -D / 2 + 0.38f, 0.05f);
		}
		// baubles hanging from the roof
		for (int k = 0; k < 4; k++) {
			float hx = -1.5f + k;
			glColor3f(0.9f, 0.9f, 0.9f);
			drawCylinderBetween(hx, 2.6f, 0.2f, hx, 3.8f, 0.2f, 0.01f, 4);
			glColor3fv(PALETTE[k]);
			drawSphere(hx, 2.55f, 0.2f, 0.13f);
		}
	}

	// ---- sign hanging from the front of the roof (type 0: it swings) ----
	glPushMatrix();
	glTranslatef(0, 3.0f, hd - 0.2f);
	if (type == 0) glRotatef(22.0f * sin(animTime * 2.2f), 1, 0, 0);   // swinging sign (rotation)
	glColor3f(0.15f, 0.12f, 0.10f);
	drawCylinderBetween(-1.1f, -0.35f, 0, -1.1f, 0, 0, 0.02f, 4);
	drawCylinderBetween( 1.1f, -0.35f, 0,  1.1f, 0, 0, 0.02f, 4);
	glColor3f(0.95f, 0.88f, 0.70f);
	drawBox(0, -0.65f, 0, 3.0f, 0.6f, 0.08f);
	glowBegin();
	glLineWidth(2.0f);
	glColor3f(0.55f, 0.08f, 0.05f);
	glPushMatrix();                                      // text on the front...
	glTranslatef(0, -0.65f, 0.045f);
	drawSignText(names[type], 2.7f, 0.32f);
	glPopMatrix();
	glPushMatrix();                                      // ...and on the back
	glTranslatef(0, -0.65f, -0.045f);
	glRotatef(180, 0, 1, 0);
	drawSignText(names[type], 2.7f, 0.32f);
	glPopMatrix();
	glLineWidth(1.0f);
	glowEnd();
	glPopMatrix();
}

void drawStalls() {
	for (int i = 0; i < 3; i++) {
		glPushMatrix();
		glTranslatef(stalls[i].x, 0, stalls[i].z);
		glRotatef(stalls[i].rotY, 0, 1, 0);
		drawStall(stalls[i].type);
		glPopMatrix();
	}
}

// -------------------------------------------------------------- snowman ----
// SPHERES (body, eyes, mouth, buttons), CONE (nose), TORUS (scarf),
// CYLINDERS + DISKS (hat, arms).  Animation: hat bounces (translation),
// right arm waves (rotation).
void drawSnowman() {
	glPushMatrix();
	glTranslatef(SNOWMAN_X, 0, SNOWMAN_Z);
	glRotatef(35, 0, 1, 0);                                 // look towards the middle of the market

	glColor3f(0.95f, 0.96f, 1.0f);
	drawSphere(0, 0.95f, 0, 1.0f);
	drawSphere(0, 2.35f, 0, 0.7f);
	drawSphere(0, 3.35f, 0, 0.48f);

	glColor3f(0.08f, 0.08f, 0.10f);
	drawSphere( 0.16f, 3.47f, 0.42f, 0.06f);               // eyes
	drawSphere(-0.16f, 3.47f, 0.42f, 0.06f);
	for (int m = 0; m < 5; m++) {                          // smile
		float mx = -0.2f + 0.1f * m;
		float my = 3.18f + 0.03f * (float)abs(m - 2);
		float mz = sqrt(0.48f * 0.48f - mx * mx - (my - 3.35f) * (my - 3.35f));
		drawSphere(mx, my, mz, 0.035f);
	}
	for (int k = 0; k < 3; k++) {                          // buttons
		float by = 2.1f + 0.25f * k;
		float bz = sqrt(0.7f * 0.7f - (by - 2.35f) * (by - 2.35f));
		drawSphere(0, by, bz, 0.06f);
	}

	glColor3f(1.0f, 0.5f, 0.1f);                           // carrot nose
	glPushMatrix();
	glTranslatef(0, 3.35f, 0.45f);
	glutSolidCone(0.07, 0.38, 10, 1);
	glPopMatrix();

	glColor3f(0.8f, 0.1f, 0.12f);                          // scarf
	drawRing(0, 2.95f, 0, 0.1f, 0.42f, 10, 24);
	drawBox(0.25f, 2.6f, 0.45f, 0.18f, 0.55f, 0.06f);

	glColor3f(0.40f, 0.25f, 0.12f);                        // stick arms
	drawCylinderBetween(-0.6f, 2.45f, 0, -1.45f, 3.0f, 0, 0.045f);
	drawCylinderBetween(-1.2f, 2.85f, 0, -1.35f, 3.15f, 0.1f, 0.03f);
	glPushMatrix();
	glTranslatef(0.6f, 2.45f, 0);
	glRotatef(25 + 20 * sin(animTime * 3), 0, 0, 1);       // waving arm
	drawCylinderBetween(0, 0, 0, 0.95f, 0, 0, 0.045f);
	drawCylinderBetween(0.7f, 0, 0, 0.9f, 0.2f, 0.05f, 0.03f);
	glPopMatrix();

	// top hat: bounces up and down
	float hatLift = 0.3f * (float)fabs(sin(animTime * 3.0f));
	glPushMatrix();
	glTranslatef(0, 3.72f + hatLift, 0);
	glRotatef(8 * sin(animTime * 3), 0, 0, 1);
	glColor3f(0.10f, 0.10f, 0.12f);
	drawCylinder(0, 0, 0, 0.55f, 0.55f, 0.05f, 24);       // brim
	drawCylinder(0, 0.05f, 0, 0.33f, 0.33f, 0.55f, 24);   // crown
	glColor3f(0.75f, 0.10f, 0.12f);
	drawCylinder(0, 0.07f, 0, 0.345f, 0.345f, 0.12f, 24); // band
	glColor3f(0.1f, 0.5f, 0.2f);
	drawEllipsoid(0.15f, 0.15f, 0.3f, 0.1f, 0.04f, 0.06f); // holly leaves
	drawEllipsoid(0.27f, 0.15f, 0.22f, 0.1f, 0.04f, 0.06f);
	glColor3f(0.9f, 0.05f, 0.05f);
	drawSphere(0.2f, 0.18f, 0.3f, 0.04f);
	glPopMatrix();

	glPopMatrix();
}

// ------------------------------------------------------ sleigh with gifts ----
// CUBES (body, runners, gifts), TORI (curled runners, bows), CYLINDERS (struts),
// SPHERE + CONE (sack).  Animation: the gifts pulse (scaling).
void drawSleigh() {
	glPushMatrix();
	glTranslatef(SLEIGH_X, 0, SLEIGH_Z);
	glRotatef(180, 0, 1, 0);                               // front of the sleigh points into the market

	glColor3f(0.85f, 0.70f, 0.30f);                        // runners
	for (int s = -1; s <= 1; s += 2) {
		float rx = s * 0.75f;
		drawBox(rx, 0.08f, 0, 0.1f, 0.08f, 3.0f);
		glPushMatrix();
		glTranslatef(rx, 0.43f, 1.5f);
		glRotatef(90, 0, 1, 0);
		glutSolidTorus(0.05, 0.35, 8, 16);
		glPopMatrix();
		for (int k = -1; k <= 1; k++) drawCylinder(rx, 0.12f, k * 1.0f, 0.04f, 0.04f, 0.4f, 6);
	}

	glColor3f(0.70f, 0.08f, 0.10f);                        // body
	drawBox(0, 0.6f, -0.1f, 1.7f, 0.25f, 2.6f);
	drawBox( 0.82f, 0.95f, -0.1f, 0.08f, 0.6f, 2.6f);
	drawBox(-0.82f, 0.95f, -0.1f, 0.08f, 0.6f, 2.6f);
	drawBox(0, 1.35f, -1.35f, 1.7f, 1.35f, 0.12f);         // backrest
	glPushMatrix();
	glTranslatef(0, 1.0f, 1.25f);
	glRotatef(-20, 1, 0, 0);
	drawBox(0, 0, 0, 1.7f, 0.65f, 0.1f);                   // front panel
	glPopMatrix();
	glColor3f(0.95f, 0.80f, 0.30f);                        // gold trim
	drawBox( 0.86f, 1.27f, -0.1f, 0.06f, 0.06f, 2.6f);
	drawBox(-0.86f, 1.27f, -0.1f, 0.06f, 0.06f, 2.6f);
	drawBox(0, 2.05f, -1.35f, 1.8f, 0.08f, 0.16f);
	glColor3f(0.10f, 0.40f, 0.20f);
	drawBox(0, 0.85f, -0.9f, 1.5f, 0.2f, 0.7f);            // seat cushion

	// gifts that pulse
	float gx[4] = { -0.35f, 0.35f, 0.0f, -0.25f };
	float gy[4] = { 0.73f, 0.73f, 0.73f, 1.28f };
	float gz[4] = { 0.40f, 0.20f, -0.35f, 0.40f };
	float gs[4] = { 0.55f, 0.45f, 0.40f, 0.35f };
	const float gc[4][6] = {
		{ 0.15f, 0.55f, 0.25f, 0.95f, 0.85f, 0.3f }, { 0.15f, 0.3f, 0.8f, 0.95f, 0.95f, 0.95f },
		{ 0.95f, 0.85f, 0.3f, 0.8f, 0.1f, 0.1f },     { 0.6f, 0.2f, 0.7f, 1.0f, 1.0f, 1.0f } };
	for (int g = 0; g < 4; g++) {
		float s = 1.0f + 0.12f * sin(animTime * 3.5f + g * 1.3f);
		glPushMatrix();
		glTranslatef(gx[g], gy[g], gz[g]);
		glRotatef(g * 25.0f, 0, 1, 0);
		glScalef(s, s, s);
		drawGift(gs[g], gc[g][0], gc[g][1], gc[g][2], gc[g][3], gc[g][4], gc[g][5]);
		glPopMatrix();
	}
	glColor3f(0.55f, 0.40f, 0.25f);                        // sack
	drawEllipsoid(0.45f, 1.3f, -0.9f, 0.32f, 0.4f, 0.28f);
	drawCone(0.45f, 1.62f, -0.9f, 0.1f, 0.25f, 8);

	glPopMatrix();
}

// ------------------------------------------------- lamp posts & lights ----
float lampFlicker(int i) {
	return 0.82f + 0.18f * sin(animTime * 9.0f + i * 2.1f) * sin(animTime * 2.3f + i);
}

// CYLINDERS (base, pole, cup), TORUS (wreath), SPHERES (glass, berries, finial), CONE (cap).
// Animation: the lamp glass flickers (colour change).
void drawLampPost(int i) {
	glPushMatrix();
	glTranslatef(lampX[i], 0, lampZ[i]);
	glColor3f(0.12f, 0.20f, 0.16f);
	drawCylinder(0, 0, 0, 0.35f, 0.28f, 0.35f, 16);
	drawCylinder(0, 0.35f, 0, 0.12f, 0.09f, 3.45f, 12);
	drawCylinder(0, 3.8f, 0, 0.10f, 0.22f, 0.18f, 12);
	glColor3f(0.10f, 0.45f, 0.20f);                        // wreath on the pole
	drawRing(0, 2.0f, 0, 0.08f, 0.2f, 8, 16);
	glColor3f(0.85f, 0.08f, 0.08f);
	drawSphere(0.2f, 2.05f, 0.1f, 0.05f);
	drawSphere(0.1f, 2.05f, 0.2f, 0.05f);
	float f = lampFlicker(i);
	glowBegin();
	glColor3f(1.0f * f, 0.82f * f, 0.45f * f);
	drawSphere(0, 4.18f, 0, 0.28f);
	glowEnd();
	glColor3f(0.12f, 0.20f, 0.16f);
	drawCone(0, 4.38f, 0, 0.40f, 0.45f, 8);
	drawSphere(0, 4.86f, 0, 0.07f);
	glPopMatrix();
}

// A sagging wire (CYLINDERS) with coloured bulbs (SPHERES) between two lamp posts.
// Animation: the bulb colours chase along the wire (colour change).
void drawStringLights(float x1, float x2, float z) {
	const int N = 17;
	const float y0 = 3.7f, sag = 0.45f;
	const float bulbCol[4][3] = { { 1, 0.2f, 0.2f }, { 0.2f, 1, 0.3f }, { 1, 0.85f, 0.2f }, { 0.3f, 0.5f, 1 } };
	float px[N + 2], py[N + 2];
	for (int k = 0; k < N + 2; k++) {
		float t = k / (float)(N + 1);
		px[k] = x1 + (x2 - x1) * t;
		py[k] = y0 - sag * 4 * t * (1 - t);              // parabola
	}
	glColor3f(0.1f, 0.1f, 0.1f);
	for (int k = 0; k < N + 1; k++) drawCylinderBetween(px[k], py[k], z, px[k + 1], py[k + 1], z, 0.015f, 5);
	glowBegin();
	for (int k = 1; k <= N; k++) {
		int c = (k + (int)(animTime * 4)) % 4;
		glColor3fv(bulbCol[c]);
		drawSphere(px[k], py[k] - 0.08f, z, 0.08f);
	}
	glowEnd();
}

void drawLampsAndLights() {
	for (int i = 0; i < LAMP_COUNT; i++) drawLampPost(i);
	drawStringLights(lampX[0] + 0.12f, lampX[1] - 0.12f, lampZ[0]);
	drawStringLights(lampX[2] + 0.12f, lampX[3] - 0.12f, lampZ[2]);
}

// -------------------------------------------------------------- visitor ----
// A child in a red winter coat with a green bobble hat (faces +z in local space).
// CYLINDERS + DISKS (legs, coat, arms), SPHERES (head, eyes, nose, boots, mittens,
// buttons, pompom), TORI (scarf, belt, hat brim), CONE (hat).
// Animation: arms and legs swing while walking.
void drawVisitor() {
	glPushMatrix();
	glTranslatef(visitor.x, 0, visitor.z);
	glRotatef(visitor.angle, 0, 1, 0);              // face the walking direction

	float swing = 35.0f * sin(visitor.walkPhase) * visitor.swingAmount;

	// legs swing around the hip
	for (int s = -1; s <= 1; s += 2) {
		glPushMatrix();
		glTranslatef(s * 0.17f, 1.0f, 0);
		glRotatef(s * swing, 1, 0, 0);
		glColor3f(0.15f, 0.20f, 0.40f);
		drawCylinder(0, -0.9f, 0, 0.11f, 0.13f, 0.9f, 12);
		glColor3f(0.35f, 0.20f, 0.10f);
		drawEllipsoid(0, -0.9f, 0.06f, 0.13f, 0.09f, 0.2f);   // boot
		glPopMatrix();
	}

	// coat
	glColor3f(0.78f, 0.12f, 0.15f);
	drawCylinder(0, 0.9f, 0, 0.42f, 0.28f, 0.95f, 20);
	glColor3f(0.15f, 0.10f, 0.08f);
	drawRing(0, 1.25f, 0, 0.04f, 0.37f, 6, 20);                 // belt
	glColor3f(0.97f, 0.97f, 0.97f);
	for (int b = 0; b < 3; b++) {
		float by = 1.4f + 0.15f * b;
		float br = 0.42f - (by - 0.9f) / 0.95f * 0.14f;
		drawSphere(0, by, br + 0.01f, 0.04f);
	}

	// arms swing opposite to the legs
	for (int s = -1; s <= 1; s += 2) {
		glPushMatrix();
		glTranslatef(s * 0.36f, 1.75f, 0);
		glRotatef(s * 10.0f, 0, 0, 1);
		glRotatef(-s * swing, 1, 0, 0);
		glColor3f(0.78f, 0.12f, 0.15f);
		drawCylinder(0, -0.7f, 0, 0.08f, 0.1f, 0.7f, 10);
		glColor3f(0.10f, 0.55f, 0.30f);
		drawSphere(0, -0.76f, 0, 0.11f);                        // mitten
		glPopMatrix();
	}

	// scarf
	glColor3f(0.10f, 0.55f, 0.30f);
	drawRing(0, 1.85f, 0, 0.08f, 0.2f, 8, 20);
	drawBox(0.12f, 1.62f, 0.27f, 0.12f, 0.4f, 0.05f);

	// head
	glColor3f(1.0f, 0.82f, 0.68f);
	drawSphere(0, 2.15f, 0, 0.3f);
	glColor3f(0.05f, 0.05f, 0.05f);
	drawSphere( 0.1f, 2.2f, 0.26f, 0.04f);
	drawSphere(-0.1f, 2.2f, 0.26f, 0.04f);
	glColor3f(0.95f, 0.35f, 0.35f);
	drawSphere(0, 2.12f, 0.3f, 0.05f);                          // cold red nose

	// bobble hat
	glPushMatrix();
	glTranslatef(0, 2.3f, 0);
	glRotatef(-15, 1, 0, 0);
	glColor3f(0.10f, 0.55f, 0.30f);
	drawCone(0, 0, 0, 0.31f, 0.55f, 16);
	glColor3f(0.97f, 0.97f, 0.97f);
	drawSphere(0, 0.55f, 0, 0.09f);
	drawRing(0, 0, 0, 0.06f, 0.28f, 8, 20);
	glPopMatrix();

	glPopMatrix();
}

// ---------------------------------------------------------------- snow ----
void drawSnow() {
	glowBegin();
	glEnable(GL_BLEND);
	glEnable(GL_POINT_SMOOTH);
	glPointSize(3.0f);
	glColor4f(1, 1, 1, 0.9f);
	glBegin(GL_POINTS);
	for (int i = 0; i < SNOW_COUNT; i++) glVertex3f(snow[i].x, snow[i].y, snow[i].z);
	glEnd();
	glDisable(GL_POINT_SMOOTH);
	glDisable(GL_BLEND);
	glowEnd();
}

// ------------------------------------------------------------------ sky ----
void drawSky() {
	glDisable(GL_FOG);
	glowBegin();
	glPushMatrix();
	glTranslatef(cam.x, 0, cam.z);           // the sky moves with the camera so it always looks far away
	glPointSize(2.0f);
	glBegin(GL_POINTS);
	for (int i = 0; i < STAR_COUNT; i++) {
		float b = starPos[i][3] * (0.75f + 0.25f * sin(realTime * 2 + i));
		glColor3f(b, b, b * 1.05f);
		glVertex3f(starPos[i][0], starPos[i][1], starPos[i][2]);
	}
	glEnd();
	glColor3f(1.0f, 0.97f, 0.85f);            // moon
	drawSphere(-60, 75, -150, 8);
	glPopMatrix();
	glowEnd();
	glEnable(GL_FOG);
}

// ============================================================================
// 6. LIGHTS, HUD, DISPLAY
// ============================================================================
void initLights() {
	glEnable(GL_LIGHTING);
	glEnable(GL_COLOR_MATERIAL);
	glColorMaterial(GL_FRONT_AND_BACK, GL_AMBIENT_AND_DIFFUSE);
	glEnable(GL_NORMALIZE);                    // keeps normals correct on scaled primitives

	GLfloat globalAmbient[] = { 0.28f, 0.28f, 0.38f, 1.0f };
	glLightModelfv(GL_LIGHT_MODEL_AMBIENT, globalAmbient);

	GLfloat zero[] = { 0, 0, 0, 1 };
	GLfloat moon[] = { 0.45f, 0.50f, 0.70f, 1 };
	glLightfv(GL_LIGHT0, GL_AMBIENT, zero);
	glLightfv(GL_LIGHT0, GL_DIFFUSE, moon);
	glLightfv(GL_LIGHT0, GL_SPECULAR, zero);
	glEnable(GL_LIGHT0);

	// lights 1..7: tree, 4 lamps, carousel, pyramid (warm point lights)
	for (int i = 1; i <= 7; i++) {
		GLenum L = GL_LIGHT0 + i;
		glLightfv(L, GL_AMBIENT, zero);
		glLightfv(L, GL_SPECULAR, zero);
		glLightf(L, GL_CONSTANT_ATTENUATION, 1.0f);
		glLightf(L, GL_LINEAR_ATTENUATION, 0.12f);
		glLightf(L, GL_QUADRATIC_ATTENUATION, 0.03f);
		glEnable(L);
	}
	glLightf(GL_LIGHT1, GL_LINEAR_ATTENUATION, 0.06f);   // tree light reaches further
	glLightf(GL_LIGHT1, GL_QUADRATIC_ATTENUATION, 0.008f);
}

void setPointLight(GLenum L, float x, float y, float z, float r, float g, float b) {
	GLfloat pos[] = { x, y, z, 1 };
	GLfloat col[] = { r, g, b, 1 };
	glLightfv(L, GL_POSITION, pos);
	glLightfv(L, GL_DIFFUSE, col);
}

// Light positions are set every frame AFTER gluLookAt so they stay fixed in the world
void updateLights() {
	GLfloat moonDir[] = { -0.3f, 1.0f, 0.5f, 0.0f };
	glLightfv(GL_LIGHT0, GL_POSITION, moonDir);

	float tw = 1.0f + 0.15f * sin(animTime * 4);
	setPointLight(GL_LIGHT1, TREE_X, 7.8f, TREE_Z, 1.0f * tw, 0.8f * tw, 0.45f * tw);
	for (int i = 0; i < LAMP_COUNT; i++) {
		float f = lampFlicker(i);
		setPointLight(GL_LIGHT2 + i, lampX[i], 4.18f, lampZ[i], 1.1f * f, 0.8f * f, 0.45f * f);
	}
	setPointLight(GL_LIGHT6, CAROUSEL_X, 4.5f, CAROUSEL_Z, 1.0f, 0.6f, 0.5f);
	setPointLight(GL_LIGHT7, PYRAMID_X, 5.0f, PYRAMID_Z, 1.0f, 0.75f, 0.4f);
}

void drawText(float x, float y, const char* s) {
	glRasterPos2f(x, y);
	for (; *s; s++) glutBitmapCharacter(GLUT_BITMAP_HELVETICA_12, *s);
}

void drawHUD() {
	glDisable(GL_LIGHTING);
	glDisable(GL_DEPTH_TEST);
	glDisable(GL_FOG);
	glMatrixMode(GL_PROJECTION);
	glPushMatrix();
	glLoadIdentity();
	gluOrtho2D(0, winW, 0, winH);
	glMatrixMode(GL_MODELVIEW);
	glPushMatrix();
	glLoadIdentity();

	const char* viewNames[5] = { "Free", "Front", "Side", "Top", "Follow" };
	char line[200];
	sprintf(line, "View: %s    Animations: %s", viewNames[viewMode], animOn ? "ON" : "OFF");

	int y = winH - 22;
	glColor3f(0, 0, 0);  drawText(13, (float)y - 1, line);
	glColor3f(1, 1, 0.7f); drawText(12, (float)y, line);
	if (showHelp) {
		const char* help[6] = {
			"Arrows: walk visitor     SPACE: start/stop animations     R: reset visitor",
			"W/S A/D Q/E: move camera (forward/back, left/right, up/down)",
			"I/K J/L: look up/down, left/right",
			"1: Front view   2: Side view   3: Top view   4: Follow visitor",
			"H: hide help    ESC: quit",
			"" };
		for (int i = 0; i < 5; i++) {
			y -= 18;
			glColor3f(0, 0, 0);  drawText(13, (float)y - 1, help[i]);
			glColor3f(1, 1, 1); drawText(12, (float)y, help[i]);
		}
	}

	glPopMatrix();
	glMatrixMode(GL_PROJECTION);
	glPopMatrix();
	glMatrixMode(GL_MODELVIEW);
	glEnable(GL_DEPTH_TEST);
	glEnable(GL_LIGHTING);
}

void Display() {
	glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
	glMatrixMode(GL_MODELVIEW);
	glLoadIdentity();

	float dx, dy, dz;
	cameraDirection(dx, dy, dz);
	if (viewMode == VIEW_FOLLOW) {             // keep the camera behind the visitor
		cam.x = visitor.x - dx * followDist;
		cam.y = 1.6f - dy * followDist;
		cam.z = visitor.z - dz * followDist;
	}
	gluLookAt(cam.x, cam.y, cam.z, cam.x + dx, cam.y + dy, cam.z + dz, 0, 1, 0);

	updateLights();
	drawSky();

	drawGround();
	drawBoundaries();
	drawChristmasTree();
	drawCarousel();
	drawPyramid();
	drawStalls();
	drawSnowman();
	drawSleigh();
	drawLampsAndLights();
	drawVisitor();
	drawSnow();

	drawHUD();
	glutSwapBuffers();
}

void Reshape(int w, int h) {
	if (h == 0) h = 1;
	winW = w; winH = h;
	glViewport(0, 0, w, h);
	glMatrixMode(GL_PROJECTION);
	glLoadIdentity();
	gluPerspective(60.0, (double)w / h, 0.1, 400.0);
	glMatrixMode(GL_MODELVIEW);
}

// ============================================================================
// 7. INPUT, TIMER, MAIN
// ============================================================================
void toggleAnimations() {
	animOn = !animOn;
	playEffect(animOn ? "anim_start.wav" : "anim_stop.wav");
}

void switchView(int key) {
	if (key == '1') setFrontView();
	if (key == '2') setSideView();
	if (key == '3') setTopView();
	if (key == '4') setFollowView();
	playEffect("view_switch.wav");
}

void KeyDown(unsigned char key, int x, int y) {
	unsigned char k = (unsigned char)tolower(key);
	keyHeld[k] = true;
	if (k == ' ') toggleAnimations();
	if (k >= '1' && k <= '4') switchView(k);
	if (k == 'r') resetVisitor();
	if (k == 'h') showHelp = !showHelp;
	if (k == 27) { stopAllSound(); exit(0); }
}

void KeyUp(unsigned char key, int x, int y) {
	keyHeld[(unsigned char)tolower(key)] = false;
}

void SpecialDown(int key, int x, int y) {
	if (key == GLUT_KEY_UP)    arrowUp = true;
	if (key == GLUT_KEY_DOWN)  arrowDown = true;
	if (key == GLUT_KEY_LEFT)  arrowLeft = true;
	if (key == GLUT_KEY_RIGHT) arrowRight = true;
}

void SpecialUp(int key, int x, int y) {
	if (key == GLUT_KEY_UP)    arrowUp = false;
	if (key == GLUT_KEY_DOWN)  arrowDown = false;
	if (key == GLUT_KEY_LEFT)  arrowLeft = false;
	if (key == GLUT_KEY_RIGHT) arrowRight = false;
}

void updateCamera(float dt) {
	const float moveSpeed = 12.0f, turnSpeed = 70.0f;
	bool changed = false;

	// rotation (look left/right/up/down)
	if (keyHeld['j']) { cam.yaw -= turnSpeed * dt; changed = true; }
	if (keyHeld['l']) { cam.yaw += turnSpeed * dt; changed = true; }
	if (keyHeld['i']) { cam.pitch += turnSpeed * dt; changed = true; }
	if (keyHeld['k']) { cam.pitch -= turnSpeed * dt; changed = true; }
	if (cam.pitch > 89.9f) cam.pitch = 89.9f;
	if (cam.pitch < -89.9f) cam.pitch = -89.9f;

	if (viewMode == VIEW_FOLLOW) {             // in follow view W/S zoom in and out
		if (keyHeld['w']) followDist -= moveSpeed * dt;
		if (keyHeld['s']) followDist += moveSpeed * dt;
		if (followDist < 4) followDist = 4;
		if (followDist > 40) followDist = 40;
		return;
	}

	// movement along the camera's own x (right), y (up) and z (forward) axes
	float fx = sin(toRad(cam.yaw)), fz = -cos(toRad(cam.yaw));   // forward (on the ground)
	float rx = cos(toRad(cam.yaw)), rz =  sin(toRad(cam.yaw));   // right
	float step = moveSpeed * dt;
	if (keyHeld['w']) { cam.x += fx * step; cam.z += fz * step; changed = true; }
	if (keyHeld['s']) { cam.x -= fx * step; cam.z -= fz * step; changed = true; }
	if (keyHeld['d']) { cam.x += rx * step; cam.z += rz * step; changed = true; }
	if (keyHeld['a']) { cam.x -= rx * step; cam.z -= rz * step; changed = true; }
	if (keyHeld['q']) { cam.y += step; changed = true; }
	if (keyHeld['e']) { cam.y -= step; changed = true; }
	if (cam.y < 0.5f) cam.y = 0.5f;

	if (changed) viewMode = VIEW_FREE;
}

void updateVisitor(float dt) {
	// directions relative to the camera, so "up" always walks away from the viewer
	float fx = sin(toRad(cam.yaw)), fz = -cos(toRad(cam.yaw));
	float rx = cos(toRad(cam.yaw)), rz =  sin(toRad(cam.yaw));
	float mx = 0, mz = 0;
	if (arrowUp)    { mx += fx; mz += fz; }
	if (arrowDown)  { mx -= fx; mz -= fz; }
	if (arrowRight) { mx += rx; mz += rz; }
	if (arrowLeft)  { mx -= rx; mz -= rz; }

	float len = sqrt(mx * mx + mz * mz);
	visitor.moving = len > 0.001f;
	if (visitor.moving) {
		mx /= len; mz /= len;
		float nx = visitor.x + mx * VISITOR_SPEED * dt;
		float nz = visitor.z + mz * VISITOR_SPEED * dt;
		// try the full move, otherwise slide along x or z (so it doesn't get stuck on corners)
		if (!isBlocked(nx, nz)) { visitor.x = nx; visitor.z = nz; }
		else if (!isBlocked(nx, visitor.z)) visitor.x = nx;
		else if (!isBlocked(visitor.x, nz)) visitor.z = nz;

		// turn smoothly to face the walking direction
		float target = atan2(mx, mz) * 180.0f / PI;
		float diff = target - visitor.angle;
		while (diff > 180) diff -= 360;
		while (diff < -180) diff += 360;
		visitor.angle += diff * (dt * 12 > 1 ? 1 : dt * 12);

		visitor.walkPhase += dt * 9.0f;
		visitor.swingAmount += dt * 5; if (visitor.swingAmount > 1) visitor.swingAmount = 1;
	} else {
		visitor.swingAmount -= dt * 5; if (visitor.swingAmount < 0) visitor.swingAmount = 0;
	}
}

void updateSnow(float dt) {
	for (int i = 0; i < SNOW_COUNT; i++) {
		Flake& f = snow[i];
		f.y -= f.speed * dt;
		f.x += sin(realTime * 0.8f + f.drift) * 0.4f * dt;
		f.z += cos(realTime * 0.6f + f.drift) * 0.3f * dt;
		if (f.y <= 0) resetFlake(f, false);    // reached the ground -> start again at the top
	}
}

int lastTimeMs = 0;
void Timer(int value) {
	int now = glutGet(GLUT_ELAPSED_TIME);
	float dt = (now - lastTimeMs) / 1000.0f;
	lastTimeMs = now;
	if (dt > 0.05f) dt = 0.05f;

	realTime += dt;
	if (animOn) animTime += dt;
	updateSnow(dt);
	updateCamera(dt);
	updateVisitor(dt);

	glutPostRedisplay();
	glutTimerFunc(16, Timer, 0);
}

void initScene() {
	quad = gluNewQuadric();
	gluQuadricNormals(quad, GLU_SMOOTH);
	for (int i = 0; i < 256; i++) keyHeld[i] = false;
	for (int i = 0; i < SNOW_COUNT; i++) resetFlake(snow[i], true);
	setupSky();
	setupObstacles();
	resetVisitor();
	setFrontView();
}

int main(int argc, char** argv) {
	glutInit(&argc, argv);
	glutInitDisplayMode(GLUT_DOUBLE | GLUT_RGB | GLUT_DEPTH);
	glutInitWindowSize(winW, winH);
	glutInitWindowPosition(60, 40);
	glutCreateWindow("Christmas Market - DMET B402 Assignment 2");

	glClearColor(0.04f, 0.06f, 0.15f, 1.0f);   // night sky
	glEnable(GL_DEPTH_TEST);
	glShadeModel(GL_SMOOTH);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

	GLfloat fogColor[] = { 0.04f, 0.06f, 0.15f, 1.0f };   // evening haze
	glFogi(GL_FOG_MODE, GL_EXP2);
	glFogfv(GL_FOG_COLOR, fogColor);
	glFogf(GL_FOG_DENSITY, 0.011f);
	glEnable(GL_FOG);

	initLights();
	initScene();

	glutDisplayFunc(Display);
	glutReshapeFunc(Reshape);
	glutKeyboardFunc(KeyDown);
	glutKeyboardUpFunc(KeyUp);
	glutSpecialFunc(SpecialDown);
	glutSpecialUpFunc(SpecialUp);
	glutIgnoreKeyRepeat(1);
	lastTimeMs = glutGet(GLUT_ELAPSED_TIME);
	glutTimerFunc(16, Timer, 0);

	createSounds();                            // synthesize the .wav files (no files need to be shipped)
	startMusic();                             // background music starts with the program

	glutMainLoop();
	return 0;
}
