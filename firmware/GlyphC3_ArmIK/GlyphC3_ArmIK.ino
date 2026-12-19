/*
  GlyphC3_ArmIK.ino  -  five-servo arm: inverse kinematics, Wi-Fi control page, per-servo calibration.
  Hackathon 4.0, PCBCupid Glyph-C3 (ESP32-C3). Geometry measured from assembly.f3d.

  Arduino IDE settings:
    Board ............ ESP32C3 Dev Module   (esp32 by Espressif)
    USB CDC On Boot .. Enabled              (IO20/IO21 are servo pins, not UART)
    Serial Monitor ... 115200 baud, "Newline"
  No extra libraries. The control page is in page.h (second tab).

  MECHANISM (top view, mm; +X right, +Y forward away from the base servos):
    Left crank  (MG995)  -+  five-bar: shafts 25 apart, cranks 89, links 89, meeting at the tip pin.
    Right crank (MG995)  -+  The carriage is bolted to the LEFT link; the turret axis is 20 mm back from the tip pin.
    Turret yaw  (MG995)     turns everything above the carriage: gripper beam + jaws, Z rack.
    Gripper     (MG995)     64 mm bar + two 48 mm links slide the two C-jaws: 128 mm open .. ~40 mm.
    Z rack      (MG90S)     17-tooth pinion (pitch radius ~8.25 mm): 0.144 mm per degree, about +-13 mm.
    The IR probe is the lower end of the rack, 33.5 mm from the turret axis.
    Work coordinates: (0,0,0) = probe position with ALL servos at 90 deg ("home").
    Heading = turret/gripper direction in the world, 0 = as at home. The IK holds it while X/Y move.

  SERVO CALIBRATION: one line per servo in SERVO_TABLE below (pulse at 0, 90 and 180 deg, direction,
  angle limits). Between those points the pulse is linear, so 0..90 and 90..180 can have different slopes.
  Change values live from the web page or with P0 / P90 / P180 / NUDGE / DIR / LIMITS, then SAVE.
  CAL prints the current values as table lines you can paste back into SERVO_TABLE.
  If you edit SERVO_TABLE and upload, the board notices the change and uses the new table.

  SAFE START: servos are limp at boot (no PWM, pins held low). Put the arm in the home pose by hand
  (cranks splayed 45 deg, gripper bar along the beam, rack mid-travel), then send ON (or press Power on
  in the page). ON checks the pose, then powers the servos ONE AT A TIME, START_GAP_MS apart
  (left crank, right crank, turret, gripper, Z). OFF or STOP during that aborts the rest.
  ON n / OFF n power a single header for bring-up and testing.
  OUTPUT RAMP: every pulse change is rate-limited at the PWM output, so no command (raw pulse,
  calibration edit, end of a raw test) can slam a servo. Idle: SPEED deg/s; IK paths: servo max.
  DIR and TYPE change a servo's direction/pulses, so they need that servo off; ROLE/DEFAULTS need all off.
  Power order tip: plug the board in first, then switch on the servo supply.

  Wi-Fi: joins STA_SSID; if that fails within 10 s it starts its own hotspot (AP_SSID, 192.168.4.1).
  Type HELP in the Serial Monitor or the page's command box.
*/

#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <ESPmDNS.h>
#include <Preferences.h>
#include <esp_system.h>
#include <math.h>
#include "page.h"

#if !ARDUINO_USB_CDC_ON_BOOT
#error "Set Tools > USB CDC On Boot > Enabled. Otherwise Serial uses UART0 on IO20/IO21, which are servo headers S4 and S5."
#endif

// ---------------- Wi-Fi ----------------
const char *STA_SSID = "";                   // leave "" to always use the board's own hotspot
const char *STA_PASS = "";
const char *AP_SSID  = "GlyphC3-Arm";
const char *AP_PASS  = "glyphc3-1234";
const char *HOSTNAME = "glypharm";         // http://glypharm.local

// ---------------- Pins ----------------
const uint8_t NCH = 5;
const uint8_t PIN[NCH] = {10, 6, 7, 20, 21};   // PCB silkscreen S1..S5 (opposite order to the schematic nets)
const uint8_t PIN_IR_DO = 5, PIN_IR_AO = 3, PIN_LIMIT = 4, PIN_LED = 1;
const uint32_t PWM_HZ = 50;                    // both MG995 and MG90S: 20 ms frame
const uint8_t  PWM_BITS = 14;
const uint32_t START_GAP_MS = 600;             // ON: pause between powering one servo and the next
const float    RAMP_MARGIN = 1.25f;            // output ramp = this x the motion speed limit

// ---------------- Roles and servo types ----------------
enum Role : uint8_t { R_LEFT, R_RIGHT, R_YAW, R_Z, R_GRIP };
const char *ROLE_NAME[5] = {"left crank", "right crank", "turret yaw", "Z rack", "gripper"};
const char *ROLE_KEY[5]  = {"LEFT", "RIGHT", "YAW", "Z", "GRIP"};
enum SType : uint8_t { T_MG995, T_MG90S };
const char *TYPE_NAME[2] = {"MG995", "MG90S"};
// Type defaults (used by TYPE n ...): pulse at 0 / 90 / 180 deg, speed cap for motion
const float TYPE_US[2][3]  = {{500, 1500, 2500},     // MG995: 500..2500 us
                              {500, 1450, 2400}};    // MG90S: 500..2400 us
const float TYPE_MAXDPS[2] = {200.0f, 300.0f};

struct Cal { float u0, u90, u180; int8_t dir; float lo, hi; };
struct ServoLine { uint8_t role, type; float u0, u90, u180; int8_t dir; float lo, hi; };

// =====================================================================================
//  PER-SERVO CALIBRATION - one line per PCB header. Edit, upload, done.
//  us@0 / us@90 / us@180 = pulse width (microseconds) for 0, 90 and 180 degrees.
//  dir -1 mirrors the servo (180 - angle). min/max = allowed angle range (soft end stops).
// =====================================================================================
const ServoLine SERVO_TABLE[NCH] = {
  //            role     type      us@0   us@90  us@180  dir  min  max
  /* S1 IO10 */ {R_LEFT,  T_MG995,  500,  1500,  2500,  +1,   0, 180},
  /* S2 IO6  */ {R_RIGHT, T_MG995,  500,  1500,  2500,  +1,   0, 180},
  /* S3 IO7  */ {R_YAW,   T_MG995,  500,  1500,  2500,  +1,   0, 180},
  /* S4 IO20 */ {R_Z,     T_MG90S,  500,  1450,  2400,  +1,   0, 180},
  /* S5 IO21 */ {R_GRIP,  T_MG995,  500,  1500,  2500,  +1,   0, 180},
};

struct Config {
  uint32_t ver, tableSum;
  uint8_t  role[NCH], type[NCH];
  Cal      cal[NCH];
  // geometry (mm, deg)
  float d, L1, L2, e, zl, zr, ou, ov, jaw, bar, lnk, pad, pr;
  float laMin, laMax, lMin, rMax, gap;
  float linSpeed, angSpeed, dwellMs;
};
const uint32_t CFG_VER = 0xA4710003;
Config cfg;

struct Pose { float x, y, z, psi, grip; };
struct Arm { float clx, cly, crx, cry, px, py, tx, ty, link, la; };   // five-bar state (base frame)
struct Home { float alx, arx, link0, px, py; bool ok; } H;             // pose with all servos at 90
const uint8_t NPTS = 8;
Pose  points[NPTS];
bool  pointSet[NPTS];

static uint32_t tableSum() {        // FNV-1a over the code table, to notice edits
  uint32_t h = 2166136261u; const uint8_t *b = (const uint8_t *)SERVO_TABLE;
  for (size_t i = 0; i < sizeof SERVO_TABLE; i++) { h ^= b[i]; h *= 16777619u; }
  return h;
}
static void servoDefaults() {
  for (uint8_t i = 0; i < NCH; i++) {
    const ServoLine &s = SERVO_TABLE[i];
    cfg.role[i] = s.role; cfg.type[i] = s.type;
    cfg.cal[i] = {s.u0, s.u90, s.u180, (int8_t)(s.dir < 0 ? -1 : 1), s.lo, s.hi};
  }
  cfg.tableSum = tableSum();
}
static void geoDefaults() {
  cfg.d = 25; cfg.L1 = 89; cfg.L2 = 89; cfg.e = 20; cfg.zl = 135; cfg.zr = 45;
  cfg.ou = -31.91f; cfg.ov = -10.32f; cfg.jaw = 150; cfg.bar = 32; cfg.lnk = 48; cfg.pad = 16; cfg.pr = 8.25f;
  cfg.laMin = 20; cfg.laMax = 160; cfg.lMin = 62; cfg.rMax = 118; cfg.gap = 10;
  cfg.linSpeed = 30; cfg.angSpeed = 60; cfg.dwellMs = 150;
}
static void defaults() { cfg.ver = CFG_VER; servoDefaults(); geoDefaults(); }

// ---------------- State ----------------
float   pos[NCH];          // commanded servo angle (deg)
bool    att[NCH];
int16_t rawUs[NCH];        // >0: raw pulse override (calibration)
float   outUs[NCH];        // pulse actually being sent (ramps toward the target)
uint8_t startQ[NCH], startN = 0, startI = 0;   // ON: servos still to power, one at a time
uint32_t startAt = 0;
enum Mode : uint8_t { M_IDLE, M_PATH, M_JOINT };
Mode  mode = M_IDLE;
Pose  cur;  bool curOk = false;
const uint8_t QN = 200;
Pose  q[QN]; uint8_t qHead = 0, qCount = 0;
bool  segOn = false; Pose segA, segB; float segT = 0, segL = 1;
float jTarget[NCH], jRate[NCH];
bool  logPts = false;      // RASTER: print the IR reading at each waypoint
uint32_t dwellUntil = 0;
String lastMsg = "";

Print *out = &Serial;
WebServer server(80);
Preferences prefs;
bool apMode = true;

uint16_t irMv = 0; bool irLow = false, limitOn = false;

// ---------------- Helpers ----------------
static inline float rad(float d) { return d * (float)M_PI / 180.0f; }
static inline float deg(float r) { return r * 180.0f / (float)M_PI; }
static float wrap180(float a) { a = fmodf(a + 180.0f, 360.0f); if (a < 0) a += 360.0f; return a - 180.0f; }
static int chOf(uint8_t role) { for (uint8_t i = 0; i < NCH; i++) if (cfg.role[i] == role) return i; return -1; }
static void msg(const char *fmt, ...) {
  char b[200]; va_list ap; va_start(ap, fmt); vsnprintf(b, sizeof b, fmt, ap); va_end(ap);
  out->println(b); lastMsg = b;
}

// ---------------- Kinematics ----------------
static char why[120];

static bool circ(float ax, float ay, float ra, float bx, float by, float rb, float sg, float &x, float &y) {
  float dx = bx - ax, dy = by - ay, d = sqrtf(dx * dx + dy * dy);
  if (d < 1e-6f || d > ra + rb || d < fabsf(ra - rb)) return false;
  float a = (ra * ra - rb * rb + d * d) / (2 * d), h = sqrtf(fmaxf(0, ra * ra - a * a));
  float mx = ax + a * dx / d, my = ay + a * dy / d;
  x = mx - sg * h * dy / d; y = my + sg * h * dx / d;
  return true;
}
// probe offset from the turret axis, in the world, for turret angle phi (deg)
static void offsetAt(float phi, float &dx, float &dy) {
  float c = cosf(rad(phi)), s = sinf(rad(phi));
  dx = cfg.ou * c - cfg.ov * s; dy = cfg.ou * s + cfg.ov * c;
}
// Five-bar forward: crank angles (servo deg) -> tip pin P, elbows, turret axis T, link angle
static bool armFk(float sL, float sR, Arm &a) {
  float tL = rad(cfg.zl + sL - 90), tR = rad(cfg.zr + sR - 90);
  a.clx = -cfg.d / 2 + cfg.L1 * cosf(tL); a.cly = cfg.L1 * sinf(tL);
  a.crx =  cfg.d / 2 + cfg.L1 * cosf(tR); a.cry = cfg.L1 * sinf(tR);
  if (!circ(a.clx, a.cly, cfg.L2, a.crx, a.cry, cfg.L2, 1, a.px, a.py)) return false;
  float ux = (a.clx - a.px) / cfg.L2, uy = (a.cly - a.py) / cfg.L2;
  a.tx = a.px + cfg.e * ux; a.ty = a.py + cfg.e * uy; a.link = deg(atan2f(uy, ux));
  a.la = deg(acosf(constrain(((a.clx - a.px) * (a.crx - a.px) + (a.cly - a.py) * (a.cry - a.py)) / (cfg.L2 * cfg.L2), -1.0f, 1.0f)));
  return true;
}
// Five-bar inverse: turret axis T (base frame) -> crank angles (elbows out)
static bool armIk(float tx, float ty, float &sL, float &sR, Arm &a) {
  if (!circ(-cfg.d / 2, 0, cfg.L1, tx, ty, cfg.L2 - cfg.e, 1, a.clx, a.cly)) return false;
  float k = cfg.L2 / (cfg.L2 - cfg.e);
  a.px = a.clx + (tx - a.clx) * k; a.py = a.cly + (ty - a.cly) * k;
  if (!circ(cfg.d / 2, 0, cfg.L1, a.px, a.py, cfg.L2, -1, a.crx, a.cry)) return false;
  sL = 90 + wrap180(deg(atan2f(a.cly, a.clx + cfg.d / 2)) - cfg.zl);
  sR = 90 + wrap180(deg(atan2f(a.cry, a.crx - cfg.d / 2)) - cfg.zr);
  a.tx = tx; a.ty = ty; a.link = deg(atan2f(a.cly - a.py, a.clx - a.px));
  a.la = deg(acosf(constrain(((a.clx - a.px) * (a.crx - a.px) + (a.cly - a.py) * (a.cry - a.py)) / (cfg.L2 * cfg.L2), -1.0f, 1.0f)));
  return true;
}
static void computeHome() {
  Arm a;
  H.ok = cfg.L2 > cfg.e && armFk(90, 90, a);
  if (!H.ok) return;
  H.link0 = a.link;
  float dx, dy; offsetAt(H.link0, dx, dy);
  H.px = a.tx + dx; H.py = a.ty + dy;
}

static float zToServo(float z) { return 90.0f + deg(z / cfg.pr); }
static float servoToZ(float s) { return cfg.pr * rad(s - 90.0f); }
static float gripOf(float s) {
  float f = rad(s - 90.0f), qq = cfg.lnk * cfg.lnk - powf(cfg.bar * sinf(f), 2);
  return 2 * (cfg.bar * cosf(f) + sqrtf(fmaxf(0, qq)) - cfg.pad);
}
static float gripMin() { return gripOf(180); }
static float gripMax() { return gripOf(90); }
// opening -> servo angle; the bar can swing either way, so stay on the side the servo is on now
static bool gripToServo(float o, float &s) {
  float h = o / 2 + cfg.pad, c = (h * h - cfg.lnk * cfg.lnk + cfg.bar * cfg.bar) / (2 * h * cfg.bar);
  if (c > 1.0005f || c < -0.0005f) return false;
  float f = deg(acosf(constrain(c, -1.0f, 1.0f)));
  int g = chOf(R_GRIP);
  s = (g >= 0 && pos[g] < 89.99f) ? 90.0f - f : 90.0f + f;
  return true;
}

static bool inLimits(uint8_t role, float a) {
  int c = chOf(role); if (c < 0) return true;
  if (a < cfg.cal[c].lo - 0.01f || a > cfg.cal[c].hi + 0.01f) {
    snprintf(why, sizeof why, "%s would need %.1f deg (S%d limits %.0f..%.0f)", ROLE_NAME[role], a, c + 1, cfg.cal[c].lo, cfg.cal[c].hi);
    return false;
  }
  return true;
}
static bool crankChecks(float sL, float sR, float la) {
  if (!inLimits(R_LEFT, sL) || !inLimits(R_RIGHT, sR)) return false;
  float tL = cfg.zl + sL - 90, tR = cfg.zr + sR - 90;
  if (tL < cfg.lMin)  { snprintf(why, sizeof why, "left crank at %.0f deg would hit the right servo hub", tL); return false; }
  if (tR > cfg.rMax)  { snprintf(why, sizeof why, "right crank at %.0f deg would hit the left servo hub", tR); return false; }
  if (tL - tR < cfg.gap) { snprintf(why, sizeof why, "cranks would cross"); return false; }
  if (la < cfg.laMin || la > cfg.laMax) { snprintf(why, sizeof why, "links %s (link angle %.0f deg)", la < cfg.laMin ? "folded" : "straightened", la); return false; }
  return true;
}

// Pose -> servo angles (indexed by role). False (and why) if not reachable or not safe.
static bool ik(const Pose &p, float s[5]) {
  if (!H.ok) { snprintf(why, sizeof why, "geometry has no home pose"); return false; }
  float phi = H.link0 + p.psi, dx, dy; offsetAt(phi, dx, dy);
  Arm a;
  if (!armIk(p.x + H.px - dx, p.y + H.py - dy, s[R_LEFT], s[R_RIGHT], a)) { snprintf(why, sizeof why, "out of reach"); return false; }
  s[R_YAW] = 90 + wrap180(phi - a.link);
  s[R_Z]   = zToServo(p.z);
  if (!gripToServo(p.grip, s[R_GRIP])) { snprintf(why, sizeof why, "gripper can't open to %.0f mm (%.0f..%.0f)", p.grip, gripMin(), gripMax()); return false; }
  if (!crankChecks(s[R_LEFT], s[R_RIGHT], a.la)) return false;
  return inLimits(R_YAW, s[R_YAW]) && inLimits(R_Z, s[R_Z]) && inLimits(R_GRIP, s[R_GRIP]);
}

// Servo angles (by role) -> pose. False (and why) if the linkage can't safely be in that shape.
static bool fk(const float s[5], Pose &p) {
  if (!H.ok) { snprintf(why, sizeof why, "geometry has no home pose"); return false; }
  Arm a;
  if (!armFk(s[R_LEFT], s[R_RIGHT], a)) { snprintf(why, sizeof why, "links can't reach each other"); return false; }
  float phi = a.link + (s[R_YAW] - 90), dx, dy; offsetAt(phi, dx, dy);
  p.psi = wrap180(phi - H.link0);
  p.x = a.tx + dx - H.px; p.y = a.ty + dy - H.py;
  p.z = servoToZ(s[R_Z]); p.grip = gripOf(s[R_GRIP]);
  if (!crankChecks(s[R_LEFT], s[R_RIGHT], a.la)) return false;
  if (!inLimits(R_YAW, s[R_YAW]) || !inLimits(R_Z, s[R_Z]) || !inLimits(R_GRIP, s[R_GRIP])) return false;
  float bL, bR; Arm b;                                     // must be the normal elbows-out shape
  if (!armIk(a.tx, a.ty, bL, bR, b) || fabsf(bL - s[R_LEFT]) > 0.5f || fabsf(bR - s[R_RIGHT]) > 0.5f) {
    snprintf(why, sizeof why, "linkage would flip into another shape"); return false;
  }
  return true;
}

static void roleAngles(const float *ch, float s[5]) { for (uint8_t r = 0; r < 5; r++) { int c = chOf(r); s[r] = c >= 0 ? ch[c] : 90; } }

// ---------------- PWM ----------------
static float pulseUs(uint8_t ch, float a) {
  const Cal &c = cfg.cal[ch];
  float b = c.dir < 0 ? 180.0f - a : a;
  float us = b <= 90 ? c.u90 + (b - 90) * (c.u90 - c.u0) / 90.0f : c.u90 + (b - 90) * (c.u180 - c.u90) / 90.0f;
  return constrain(us, 400.0f, 2600.0f);
}
static uint32_t usToDuty(float us) { return (uint32_t)(us * ((1 << PWM_BITS) - 1) / (1000000.0f / PWM_HZ) + 0.5f); }
static float targetUs(uint8_t ch) { return rawUs[ch] > 0 ? (float)rawUs[ch] : pulseUs(ch, pos[ch]); }
// Output ramp: the pulse sent to a servo moves toward its target at a limited rate, whatever caused
// the change. IK paths may use the servo's full speed (+25 %); everything else (joint moves, raw
// pulses, calibration edits) is held to the SPEED deg/s setting (+25 %).
static void servicePwm(float dt) {
  for (uint8_t ch = 0; ch < NCH; ch++) {
    if (!att[ch]) continue;
    const Cal &c = cfg.cal[ch];
    float usPerDeg = fmaxf(fabsf(c.u180 - c.u0) / 180.0f, 5.0f);
    float dps = (mode == M_PATH ? TYPE_MAXDPS[cfg.type[ch]] : cfg.angSpeed) * RAMP_MARGIN;
    float step = dps * usPerDeg * dt, t = targetUs(ch), d = t - outUs[ch];
    float nu = fabsf(d) <= step ? t : outUs[ch] + (d > 0 ? step : -step);
    if (nu != outUs[ch]) { outUs[ch] = nu; ledcWrite(PIN[ch], usToDuty(nu)); }
  }
}
// Powering a servo: it goes to its commanded angle at its own speed (its real position is unknown),
// which is why ON checks the pose first and powers the servos one at a time.
static bool attachCh(uint8_t ch) {
  if (att[ch]) return true;
  if (!ledcAttach(PIN[ch], PWM_HZ, PWM_BITS)) { msg("ERR PWM attach failed on S%u", ch + 1); return false; }
  outUs[ch] = targetUs(ch); ledcWrite(PIN[ch], usToDuty(outUs[ch]));
  att[ch] = true; return true;
}
static void detachCh(uint8_t ch) {
  if (!att[ch]) return;
  ledcDetach(PIN[ch]); pinMode(PIN[ch], OUTPUT); digitalWrite(PIN[ch], LOW); att[ch] = false;
}
static bool armOn() { for (uint8_t i = 0; i < NCH; i++) if (!att[i]) return false; return true; }
static bool anyOn() { for (uint8_t i = 0; i < NCH; i++) if (att[i]) return true; return false; }
static bool starting() { return startI < startN; }
static void abortStart() { startN = startI = 0; }

// ---------------- Motion ----------------
static void stopAll() {
  mode = M_IDLE; qCount = 0; segOn = false; logPts = false; dwellUntil = 0;
  for (uint8_t i = 0; i < NCH; i++) jTarget[i] = pos[i];
}
static void refreshPose() { float s[5]; roleAngles(pos, s); curOk = fk(s, cur); }

static float poseDist(const Pose &a, const Pose &b) {
  return fmaxf(fmaxf(hypotf(b.x - a.x, b.y - a.y), fabsf(b.psi - a.psi) * 0.5f),
               fmaxf(fmaxf(fabsf(b.z - a.z) * 3.0f, fabsf(b.grip - a.grip) * 0.5f), 1e-6f));
}
static Pose lerp(const Pose &a, const Pose &b, float f) {
  return {a.x + (b.x - a.x) * f, a.y + (b.y - a.y) * f, a.z + (b.z - a.z) * f, a.psi + (b.psi - a.psi) * f, a.grip + (b.grip - a.grip) * f};
}
static bool needOn() {
  if (armOn() && !starting()) return true;
  if (starting()) msg("ERR still powering up the servos one by one; wait for \"all servos on\"");
  else if (anyOn()) msg("ERR only some servos are on; IK moves need all five (ON)");
  else msg("ERR servos are off. Put the arm in the home pose by hand and send ON.");
  return false;
}

static bool pathOk(Pose a, const Pose *pts, uint8_t n, bool quiet) {
  float s[5];
  for (uint8_t k = 0; k < n; k++) {
    int steps = max(1, (int)ceilf(poseDist(a, pts[k])));
    for (int i = 1; i <= steps; i++) {
      Pose p = lerp(a, pts[k], (float)i / steps);
      if (!ik(p, s)) { if (!quiet) msg("ERR refused: at X %.1f Y %.1f Z %.1f the %s", p.x, p.y, p.z, why); return false; }
    }
    a = pts[k];
  }
  return true;
}
// Chain of poses, every segment checked at <=1 mm steps before anything moves.
static bool startPath(const Pose *pts, uint8_t n) {
  if (!needOn()) return false;
  if (!curOk) { msg("ERR current pose is not valid (%s); send HOME", why); return false; }
  if (n == 0 || n > QN) { msg("ERR 1..%u points", QN); return false; }
  if (!pathOk(cur, pts, n, false)) return false;
  stopAll();
  for (uint8_t k = 0; k < n; k++) q[k] = pts[k];
  qHead = 0; qCount = n; mode = M_PATH;
  return true;
}
static bool movePose(const Pose &p) { return startPath(&p, 1); }

// Joint move: all servos finish together; checked at 0.5 deg steps. With servos off it only sets the angles.
static bool startJoint(const float tgt[NCH]) {
  for (uint8_t i = 0; i < NCH; i++)
    if (tgt[i] < cfg.cal[i].lo - 0.01f || tgt[i] > cfg.cal[i].hi + 0.01f) { msg("ERR refused: S%u %.1f deg is outside its limits %.0f..%.0f", i + 1, tgt[i], cfg.cal[i].lo, cfg.cal[i].hi); return false; }
  float s[5]; Pose p;
  roleAngles(tgt, s);
  if (!fk(s, p)) { msg("ERR refused: target %s", why); return false; }
  if (!anyOn()) {                                  // limp: just set where the servos will start
    for (uint8_t i = 0; i < NCH; i++) { pos[i] = jTarget[i] = tgt[i]; rawUs[i] = 0; }
    refreshPose(); msg("OK angles set (servos are off; ON powers them here)"); return true;
  }
  if (starting()) { msg("ERR still powering up the servos one by one"); return false; }
  // Some or all servos on: powered ones move at SPEED; limp ones only take the new angle.
  float big = 0;
  for (uint8_t i = 0; i < NCH; i++) big = fmaxf(big, fabsf(tgt[i] - pos[i]));
  int steps = max(1, (int)ceilf(big / 0.5f));
  for (int k = 1; k < steps; k++) {
    float a[NCH];
    for (uint8_t i = 0; i < NCH; i++) a[i] = pos[i] + (tgt[i] - pos[i]) * k / steps;
    roleAngles(a, s);
    if (!fk(s, p)) { msg("ERR refused: on the way, %s. Use XY/HOME, or OFF, set the arm by hand, A ..., ON.", why); return false; }
  }
  stopAll();
  float t = big / cfg.angSpeed;
  for (uint8_t i = 0; i < NCH; i++) { jTarget[i] = tgt[i]; jRate[i] = t > 0 ? fabsf(tgt[i] - pos[i]) / t : cfg.angSpeed; rawUs[i] = 0; }
  mode = M_JOINT;
  return true;
}

static void sampleIr() {
  uint32_t s = 0; for (uint8_t k = 0; k < 4; k++) s += analogReadMilliVolts(PIN_IR_AO);
  irMv = s / 4; irLow = digitalRead(PIN_IR_DO) == LOW;
}

// ON: power the next servo in the queue once START_GAP_MS has passed since the previous one.
static void serviceStart(uint32_t now) {
  if (!starting() || (int32_t)(now - startAt) < 0) return;
  uint8_t ch = startQ[startI++];
  rawUs[ch] = 0;
  if (!attachCh(ch)) { abortStart(); return; }
  Serial.printf("EVT S%u (%s) on\n", ch + 1, ROLE_NAME[cfg.role[ch]]);
  startAt = now + START_GAP_MS;
  if (!starting()) { abortStart(); refreshPose(); msg("OK all servos on"); }
}

static void stepMotion(uint32_t now, float dt);
static void serviceMotion() {
  static uint32_t last = 0;
  uint32_t now = millis();
  if (now - last < 20) return;
  float dt = fminf((now - last) / 1000.0f, 0.05f);
  last = now;
  bool blink = (mode != M_IDLE || starting()) && (now / 150) % 2;
  digitalWrite(PIN_LED, anyOn() && !blink);                // on = powered, blink = moving / powering up
  serviceStart(now);
  stepMotion(now, dt);
  servicePwm(dt);
}

static void stepMotion(uint32_t now, float dt) {
  if (mode == M_JOINT) {
    bool done = true;
    for (uint8_t i = 0; i < NCH; i++) {
      float d = jTarget[i] - pos[i], st = jRate[i] * dt;
      if (fabsf(d) <= st) pos[i] = jTarget[i]; else { pos[i] += d > 0 ? st : -st; done = false; }
    }
    if (done) { mode = M_IDLE; refreshPose(); msg("DONE"); }
    return;
  }
  if (mode != M_PATH) return;
  if (dwellUntil) {                                    // RASTER: let the servos settle, then read the IR
    if ((int32_t)(now - dwellUntil) < 0) return;
    dwellUntil = 0; sampleIr();
    Serial.printf("PT %.2f %.2f %u %d\n", cur.x, cur.y, irMv, irLow ? 1 : 0);
    if (qCount == 0) { mode = M_IDLE; logPts = false; msg("DONE raster"); return; }
  }
  if (!segOn) {
    if (qCount == 0) { mode = M_IDLE; return; }
    segA = cur; segB = q[qHead++]; qCount--; segT = 0; segL = poseDist(segA, segB); segOn = true;
  }
  float s[5], dT = cfg.linSpeed * dt / segL;
  Pose p = cur;
  for (uint8_t tryN = 0; tryN < 4; tryN++) {           // slow down where a servo would have to turn too fast
    p = lerp(segA, segB, fminf(1.0f, segT + dT));
    if (!ik(p, s)) { msg("ERR stopped: %s", why); stopAll(); return; }
    float worst = 0;
    for (uint8_t r = 0; r < 5; r++) { int c = chOf(r); if (c < 0) continue;
      worst = fmaxf(worst, fabsf(s[r] - pos[c]) / (TYPE_MAXDPS[cfg.type[c]] * dt)); }
    if (worst <= 1.0f || tryN == 3) break;
    dT /= worst * 1.05f;
  }
  segT = fminf(1.0f, segT + dT);
  for (uint8_t r = 0; r < 5; r++) { int c = chOf(r); if (c >= 0) { pos[c] = s[r]; rawUs[c] = 0; } }
  cur = p; curOk = true;
  if (segT >= 1.0f) {
    segOn = false;
    if (logPts) { dwellUntil = now + (uint32_t)cfg.dwellMs; if (!dwellUntil) dwellUntil = 1; return; }
    if (qCount == 0) { mode = M_IDLE; msg("DONE X %.2f Y %.2f Z %.2f heading %.1f grip %.1f", cur.x, cur.y, cur.z, cur.psi, cur.grip); }
  }
}

// ---------------- Flash ----------------
static void load() {
  defaults();
  prefs.begin("armik", true);
  bool have = prefs.getUInt("ver", 0) == CFG_VER && prefs.getBytesLength("cfg") == sizeof cfg;
  if (have) prefs.getBytes("cfg", &cfg, sizeof cfg);
  if (prefs.getBytesLength("pts") == sizeof points) prefs.getBytes("pts", points, sizeof points);
  if (prefs.getBytesLength("pset") == sizeof pointSet) prefs.getBytes("pset", pointSet, sizeof pointSet);
  prefs.end();
  if (have && cfg.tableSum != tableSum()) {
    servoDefaults();
    Serial.println("SERVO_TABLE in the code has changed: using it (SAVE to store).");
  }
  computeHome();
}
static void save() {
  prefs.begin("armik", false);
  prefs.putUInt("ver", CFG_VER);
  prefs.putBytes("cfg", &cfg, sizeof cfg);
  prefs.putBytes("pts", points, sizeof points);
  prefs.putBytes("pset", pointSet, sizeof pointSet);
  prefs.end();
}

// ---------------- Reports ----------------
static void printWhere() {
  out->printf("Servos %s, mode %s\n", starting() ? "powering up one by one" : armOn() ? "ON" : anyOn() ? "partly on" : "OFF (limp)", mode == M_IDLE ? "idle" : mode == M_PATH ? "moving (IK)" : "moving (joints)");
  for (uint8_t i = 0; i < NCH; i++)
    out->printf("  S%u IO%-2u %-11s %-5s %6.1f deg %5.0f us %s\n", i + 1, PIN[i], ROLE_NAME[cfg.role[i]], TYPE_NAME[cfg.type[i]], pos[i],
                att[i] ? outUs[i] : targetUs(i), att[i] ? (rawUs[i] > 0 ? "(raw pulse)" : "") : "(limp)");
  if (curOk) out->printf("  probe X %+.2f Y %+.2f Z %+.2f mm  heading %+.1f deg  gripper %.1f mm\n", cur.x, cur.y, cur.z, cur.psi, cur.grip);
  else out->printf("  pose not valid: %s\n", why);
  out->printf("  IR %u mV (%s)  limit %s  speed %.0f mm/s %.0f deg/s\n", irMv, irLow ? "LOW" : "high", limitOn ? "ACTIVE" : "inactive", cfg.linSpeed, cfg.angSpeed);
}
static void printCal() {
  out->println("  // paste into SERVO_TABLE:\n  //            role     type      us@0   us@90  us@180  dir  min  max");
  for (uint8_t i = 0; i < NCH; i++) {
    const Cal &c = cfg.cal[i];
    char role[10]; snprintf(role, sizeof role, "R_%s,", ROLE_KEY[cfg.role[i]]);
    out->printf("  /* S%u IO%-2u */ {%-8s %s, %5.0f, %5.0f, %5.0f, %+d, %4.0f, %3.0f},\n", i + 1, PIN[i], role,
                cfg.type[i] == T_MG90S ? "T_MG90S" : "T_MG995", c.u0, c.u90, c.u180, c.dir, c.lo, c.hi);
  }
}
struct GeoKey { const char *k; float *v; };
static GeoKey geoKeys[] = {{"D", &cfg.d}, {"L1", &cfg.L1}, {"L2", &cfg.L2}, {"E", &cfg.e}, {"ZL", &cfg.zl}, {"ZR", &cfg.zr},
  {"OU", &cfg.ou}, {"OV", &cfg.ov}, {"JAW", &cfg.jaw}, {"BAR", &cfg.bar}, {"LNK", &cfg.lnk}, {"PAD", &cfg.pad}, {"PR", &cfg.pr},
  {"LAMIN", &cfg.laMin}, {"LAMAX", &cfg.laMax}, {"LMIN", &cfg.lMin}, {"RMAX", &cfg.rMax}, {"GAP", &cfg.gap}, {"DWELL", &cfg.dwellMs}};
static void printGeo() {
  for (auto &g : geoKeys) out->printf("%s=%.2f ", g.k, *g.v);
  out->printf("\nhome probe is %.2f mm ahead of the crank shafts, %.2f mm to the side\n", H.py, H.px);
}

static void printHelp() {
  out->print(F(
    "Power:  ON (checks the pose, then powers the servos one at a time)  OFF (all limp)  STOP (hold)\n"
    "        ON n / OFF n (one header only)   Servo outputs always ramp; nothing jumps\n"
    "Move the probe (mm; heading in deg):\n"
    "  HOME | XY x y | JOG dx dy | Z z | DZ dz | HEAD deg | GRIP mm | MOVE x y z head grip\n"
    "  SQUARE [w h] | CIRCLE [r] | RASTER w h step [cx cy]  (prints PT x y mV ir at each point)\n"
    "  CHECK x y [head]   is it reachable? prints the servo angles\n"
    "Servos (n = PCB header 1..5):\n"
    "  S n deg  (checked against the linkage)  |  A a1 a2 a3 a4 a5  (all five, joint move)\n"
    "  With servos off, S / A / HOME only set the angles ON will power up at.\n"
    "Points: TEACH n | GOTO n | POINTS   (n = 1..8)\n"
    "Calibration (per servo):  CAL (prints SERVO_TABLE lines)\n"
    "  P0 n us | P90 n us | P180 n us | PULSES n us0 us90 us180 | NUDGE n +-us (moves all three)\n"
    "  DIR n 1|-1 | LIMITS n lo hi | TYPE n MG995|MG90S (type defaults) | ROLE n LEFT|RIGHT|YAW|Z|GRIP (servos off)\n"
    "  PULSE n us (raw pulse to find end stops; any move returns to angles)\n"
    "  GEO (show) | GEO key value | SAVE | DEFAULTS (servos off)\n"
    "Info:  WHERE | SPEED mm/s [deg/s] | IR | WIFI | HELP\n"));
}

static void printWifi() {
  if (apMode) out->printf("Wi-Fi hotspot \"%s\" (password \"%s\") -> http://%s  or http://%s.local\n", AP_SSID, AP_PASS, WiFi.softAPIP().toString().c_str(), HOSTNAME);
  else out->printf("Wi-Fi joined \"%s\" -> http://%s  or http://%s.local (RSSI %d dBm)\n", STA_SSID, WiFi.localIP().toString().c_str(), HOSTNAME, WiFi.RSSI());
}

// ---------------- Commands ----------------
static bool num(char *&p, float &v) {
  while (*p == ' ' || *p == ',' || *p == '\t') p++;
  if (!*p) return false;
  char *e; v = strtof(p, &e); if (e == p || !isfinite(v)) return false; p = e; return true;
}
static bool word(char *&p, char *w, size_t n) {
  while (*p == ' ' || *p == ',' || *p == '\t') p++;
  size_t k = 0; while (*p && *p != ' ' && *p != ',' && *p != '\t' && k < n - 1) w[k++] = toupper(*p++);
  w[k] = 0; return k > 0;
}
static int hdr(char *&p) { float v; if (!num(p, v) || v < 1 || v > NCH || v != floorf(v)) { msg("ERR servo number 1..5 (PCB header S1..S5)"); return -1; } return (int)v - 1; }
static void calChanged(int ch) {
  const Cal &c = cfg.cal[ch];
  rawUs[ch] = 0;                                     // the output ramps to the new pulse
  msg("OK S%d: 0deg %.0f us, 90deg %.0f us, 180deg %.0f us, dir %+d (SAVE to keep)", ch + 1, c.u0, c.u90, c.u180, c.dir);
}

static void handle(char *line) {
  char *p = line, cmd[12];
  if (!word(p, cmd, sizeof cmd)) return;
  float a, b, c, d, e;
  Pose t = cur;

  if (!strcmp(cmd, "HELP") || !strcmp(cmd, "?")) printHelp();
  else if (!strcmp(cmd, "ON")) {
    if (starting()) { msg("OK already powering up (OFF aborts)"); return; }
    float s[5]; Pose pp; roleAngles(pos, s);
    if (!fk(s, pp)) { msg("ERR the angles to power up at are not a valid pose (%s). Send A 90 90 90 90 90 first.", why); return; }
    char *q = p; float v;
    if (num(q, v)) {                                   // ON n: just this header
      int ch = hdr(p); if (ch < 0) return;
      if (att[ch]) { msg("OK S%d is already on", ch + 1); return; }
      stopAll(); rawUs[ch] = 0;
      if (attachCh(ch)) { refreshPose(); msg("OK S%d (%s) on at %.1f deg", ch + 1, ROLE_NAME[cfg.role[ch]], pos[ch]); }
      return;
    }
    stopAll(); abortStart();
    const uint8_t order[5] = {R_LEFT, R_RIGHT, R_YAW, R_GRIP, R_Z};
    for (uint8_t r : order) { int ch = chOf(r); if (ch >= 0 && !att[ch]) startQ[startN++] = (uint8_t)ch; }
    if (!startN) { msg("OK all servos already on"); return; }
    startAt = millis();
    msg("OK powering up %u servo%s one at a time, %u ms apart (OFF or STOP aborts)", startN, startN > 1 ? "s" : "", (unsigned)START_GAP_MS);
  }
  else if (!strcmp(cmd, "OFF")) {
    char *q = p; float v;
    abortStart(); stopAll();
    if (num(q, v)) {                                   // OFF n: just this header
      int ch = hdr(p); if (ch < 0) return;
      detachCh(ch); rawUs[ch] = 0; refreshPose(); msg("OK S%d limp", ch + 1); return;
    }
    for (uint8_t i = 0; i < NCH; i++) { detachCh(i); rawUs[i] = 0; }
    refreshPose(); msg("OK all servos limp");
  }
  else if (!strcmp(cmd, "STOP")) {
    bool wasStarting = starting(); abortStart(); stopAll(); refreshPose();
    msg(wasStarting ? "OK stopped; power-up aborted (servos already on stay on; ON continues)" : "OK stopped");
  }
  else if (!strcmp(cmd, "HOME")) {
    Pose h = {0, 0, 0, 0, gripMax()};
    if (armOn() && curOk && pathOk(cur, &h, 1, true) && movePose(h)) { msg("OK homing"); return; }
    float all[NCH]; for (uint8_t i = 0; i < NCH; i++) all[i] = 90;
    if (startJoint(all) && mode == M_JOINT) msg("OK homing (joint move)");
  }
  else if (!strcmp(cmd, "XY") || !strcmp(cmd, "JOG")) {
    if (!num(p, a) || !num(p, b)) { msg("ERR usage: %s x y", cmd); return; }
    if (cmd[0] == 'J') { t.x += a; t.y += b; } else { t.x = a; t.y = b; }
    if (movePose(t)) msg("OK to X %.1f Y %.1f", t.x, t.y);
  }
  else if (!strcmp(cmd, "Z") || !strcmp(cmd, "DZ")) {
    if (!num(p, a)) { msg("ERR usage: %s mm", cmd); return; }
    t.z = cmd[0] == 'D' ? t.z + a : a;
    if (movePose(t)) msg("OK Z %.1f", t.z);
  }
  else if (!strcmp(cmd, "HEAD")) { if (!num(p, a)) { msg("ERR usage: HEAD deg"); return; } t.psi = a; if (movePose(t)) msg("OK heading %.1f", a); }
  else if (!strcmp(cmd, "GRIP")) { if (!num(p, a)) { msg("ERR usage: GRIP mm (%.0f..%.0f)", gripMin(), gripMax()); return; } t.grip = a; if (movePose(t)) msg("OK gripper %.1f mm", a); }
  else if (!strcmp(cmd, "MOVE")) {
    if (!num(p, a) || !num(p, b) || !num(p, c) || !num(p, d) || !num(p, e)) { msg("ERR usage: MOVE x y z heading grip"); return; }
    t = {a, b, c, d, e}; if (movePose(t)) msg("OK");
  }
  else if (!strcmp(cmd, "SQUARE")) {
    float w = num(p, a) ? a : 80, h = num(p, b) ? b : 50;
    Pose pts[6]; const float xs[6] = {-w / 2, w / 2, w / 2, -w / 2, -w / 2, 0}, ys[6] = {-h / 2, -h / 2, h / 2, h / 2, -h / 2, 0};
    for (uint8_t k = 0; k < 6; k++) { pts[k] = cur; pts[k].x = xs[k]; pts[k].y = ys[k]; }
    if (startPath(pts, 6)) msg("OK square %.0f x %.0f around the datum", w, h);
  }
  else if (!strcmp(cmd, "CIRCLE")) {
    float r = num(p, a) ? a : 25; const uint8_t N = 72; static Pose pts[N + 2];
    for (uint8_t k = 0; k <= N; k++) { pts[k] = cur; pts[k].x = r * cosf(2 * M_PI * k / N); pts[k].y = r * sinf(2 * M_PI * k / N); }
    pts[N + 1] = cur; pts[N + 1].x = 0; pts[N + 1].y = 0;
    if (startPath(pts, N + 2)) msg("OK circle r %.0f around the datum", r);
  }
  else if (!strcmp(cmd, "RASTER")) {
    if (!num(p, a) || !num(p, b) || !num(p, c) || c <= 0 || a < 0 || b < 0) { msg("ERR usage: RASTER w h step [cx cy]"); return; }
    float cx = num(p, d) ? d : 0, cy = num(p, e) ? e : 0;
    int nx = (int)floorf(a / c + 1e-4f) + 1, ny = (int)floorf(b / c + 1e-4f) + 1;
    if (nx * ny > QN) { msg("ERR %d points; max %u (use a bigger step)", nx * ny, QN); return; }
    static Pose pts[QN]; int n = 0;
    for (int j = 0; j < ny; j++) for (int i = 0; i < nx; i++) {
      int ii = (j % 2) ? nx - 1 - i : i; pts[n] = cur; pts[n].x = cx - a / 2 + ii * c; pts[n].y = cy - b / 2 + j * c; n++; }
    if (startPath(pts, (uint8_t)n)) { logPts = true; msg("OK raster %d points; PT x y mV ir lines follow on serial", n); }
  }
  else if (!strcmp(cmd, "CHECK")) {
    if (!num(p, a) || !num(p, b)) { msg("ERR usage: CHECK x y [heading]"); return; }
    Pose pp = curOk ? cur : Pose{0, 0, 0, 0, gripMax()}; pp.x = a; pp.y = b; if (num(p, c)) pp.psi = c;
    float s[5];
    if (ik(pp, s)) msg("OK left %.1f right %.1f yaw %.1f Z %.1f grip %.1f", s[R_LEFT], s[R_RIGHT], s[R_YAW], s[R_Z], s[R_GRIP]);
    else msg("NO %s", why);
  }
  else if (!strcmp(cmd, "S")) {
    int ch = hdr(p); if (ch < 0) return;
    if (!num(p, a)) { msg("ERR usage: S n deg"); return; }
    float tg[NCH]; for (uint8_t i = 0; i < NCH; i++) tg[i] = pos[i];
    tg[ch] = a;
    if (startJoint(tg) && mode == M_JOINT) msg("OK S%d -> %.1f", ch + 1, a);
  }
  else if (!strcmp(cmd, "A")) {
    float tg[NCH];
    for (uint8_t i = 0; i < NCH; i++) if (!num(p, tg[i])) { msg("ERR usage: A a1 a2 a3 a4 a5"); return; }
    if (startJoint(tg) && mode == M_JOINT) msg("OK");
  }
  else if (!strcmp(cmd, "PULSE")) {
    int ch = hdr(p); if (ch < 0) return;
    if (!num(p, a) || a < 400 || a > 2600) { msg("ERR usage: PULSE n us (400..2600)"); return; }
    if (starting()) { msg("ERR still powering up the servos one by one"); return; }
    stopAll(); rawUs[ch] = (int16_t)a;              // a powered servo ramps there at SPEED deg/s
    if (!att[ch] && !attachCh(ch)) { rawUs[ch] = 0; return; }
    curOk = false; snprintf(why, sizeof why, "S%d is on a raw pulse", ch + 1);
    msg("OK S%d raw %d us. HOME or any S/A move returns to angle mode.", ch + 1, (int)a);
  }
  else if (!strcmp(cmd, "WHERE") || !strcmp(cmd, "STATUS")) printWhere();
  else if (!strcmp(cmd, "SPEED")) {
    if (num(p, a)) cfg.linSpeed = constrain(a, 1.0f, 150.0f);
    if (num(p, b)) cfg.angSpeed = constrain(b, 1.0f, 300.0f);
    msg("OK speed %.0f mm/s, %.0f deg/s", cfg.linSpeed, cfg.angSpeed);
  }
  else if (!strcmp(cmd, "TEACH") || !strcmp(cmd, "GOTO")) {
    if (!num(p, a) || a < 1 || a > NPTS) { msg("ERR usage: %s n (1..%u)", cmd, NPTS); return; }
    int k = (int)a - 1;
    if (cmd[0] == 'T') { if (!curOk) { msg("ERR pose not valid"); return; } points[k] = cur; pointSet[k] = true; msg("OK point %d = X %.1f Y %.1f Z %.1f (SAVE to keep)", k + 1, cur.x, cur.y, cur.z); }
    else { if (!pointSet[k]) { msg("ERR point %d not set", k + 1); return; } if (movePose(points[k])) msg("OK to point %d", k + 1); }
  }
  else if (!strcmp(cmd, "POINTS")) {
    bool any = false;
    for (uint8_t k = 0; k < NPTS; k++) if (pointSet[k]) { any = true; out->printf("  %u: X %.1f Y %.1f Z %.1f heading %.1f grip %.1f\n", k + 1, points[k].x, points[k].y, points[k].z, points[k].psi, points[k].grip); }
    if (!any) msg("No points taught (TEACH n)");
  }
  else if (!strcmp(cmd, "CAL")) printCal();
  else if (!strcmp(cmd, "P0") || !strcmp(cmd, "P90") || !strcmp(cmd, "P180") || !strcmp(cmd, "CENTER") || !strcmp(cmd, "NUDGE")) {
    int ch = hdr(p); if (ch < 0) return;
    if (!num(p, a)) { msg("ERR usage: %s n us", cmd); return; }
    Cal &cc = cfg.cal[ch];
    if (!strcmp(cmd, "NUDGE") || !strcmp(cmd, "CENTER")) {      // shift the whole curve
      float sh = cmd[0] == 'N' ? a : a - cc.u90;
      if (cc.u0 + sh < 400 || cc.u180 + sh > 2600 || cc.u0 + sh > 2600 || cc.u180 + sh < 400) { msg("ERR pulses must stay in 400..2600 us"); return; }
      cc.u0 += sh; cc.u90 += sh; cc.u180 += sh;
    } else {
      if (a < 400 || a > 2600) { msg("ERR pulse 400..2600 us"); return; }
      if (!strcmp(cmd, "P0")) cc.u0 = a; else if (!strcmp(cmd, "P90")) cc.u90 = a; else cc.u180 = a;
    }
    calChanged(ch);
  }
  else if (!strcmp(cmd, "PULSES")) {
    int ch = hdr(p); if (ch < 0) return;
    if (!num(p, a) || !num(p, b) || !num(p, c) || a < 400 || c > 2600 || a > 2600 || c < 400 || b < 400 || b > 2600) { msg("ERR usage: PULSES n us0 us90 us180 (400..2600)"); return; }
    cfg.cal[ch].u0 = a; cfg.cal[ch].u90 = b; cfg.cal[ch].u180 = c; calChanged(ch);
  }
  else if (!strcmp(cmd, "DIR")) {
    int ch = hdr(p); if (ch < 0) return;
    if (!num(p, a)) { msg("ERR usage: DIR n 1|-1"); return; }
    if (att[ch] || starting()) { msg("ERR send OFF %d first: flipping direction while powered would swing the joint", ch + 1); return; }
    cfg.cal[ch].dir = a < 0 ? -1 : 1; calChanged(ch);
  }
  else if (!strcmp(cmd, "LIMITS")) {
    int ch = hdr(p); if (ch < 0) return;
    if (!num(p, a) || !num(p, b) || a >= b) { msg("ERR usage: LIMITS n lo hi"); return; }
    cfg.cal[ch].lo = constrain(a, 0.0f, 180.0f); cfg.cal[ch].hi = constrain(b, 0.0f, 180.0f);
    refreshPose();
    msg("OK S%d limits %.0f..%.0f (SAVE to keep)", ch + 1, cfg.cal[ch].lo, cfg.cal[ch].hi);
  }
  else if (!strcmp(cmd, "TYPE")) {
    int ch = hdr(p); if (ch < 0) return; char w[8];
    if (!word(p, w, sizeof w) || (strcmp(w, "MG995") && strcmp(w, "MG90S"))) { msg("ERR usage: TYPE n MG995|MG90S"); return; }
    uint8_t ty = !strcmp(w, "MG90S") ? T_MG90S : T_MG995;
    if (att[ch] || starting()) { msg("ERR send OFF %d first: new type pulses would move a powered servo", ch + 1); return; }
    cfg.type[ch] = ty; cfg.cal[ch].u0 = TYPE_US[ty][0]; cfg.cal[ch].u90 = TYPE_US[ty][1]; cfg.cal[ch].u180 = TYPE_US[ty][2];
    calChanged(ch);
  }
  else if (!strcmp(cmd, "ROLE")) {
    int ch = hdr(p); if (ch < 0) return; char w[8];
    if (!word(p, w, sizeof w)) { msg("ERR usage: ROLE n LEFT|RIGHT|YAW|Z|GRIP"); return; }
    int r = -1; for (uint8_t k = 0; k < 5; k++) if (!strcmp(w, ROLE_KEY[k])) r = k;
    if (r < 0) { msg("ERR role LEFT|RIGHT|YAW|Z|GRIP"); return; }
    if (anyOn()) { msg("ERR send OFF first: changing roles while powered would make servos jump"); return; }
    int other = chOf(r); cfg.role[other] = cfg.role[ch]; cfg.role[ch] = r;   // swap the two headers' roles
    refreshPose(); msg("OK S%d = %s, S%d = %s (SAVE to keep)", ch + 1, ROLE_NAME[r], other + 1, ROLE_NAME[cfg.role[other]]);
  }
  else if (!strcmp(cmd, "GEO")) {
    char w[8];
    if (!word(p, w, sizeof w)) { printGeo(); return; }
    if (!num(p, a)) { msg("ERR usage: GEO key value"); return; }
    for (auto &g : geoKeys) if (!strcmp(w, g.k)) {
      if (mode != M_IDLE) { msg("ERR stop first"); return; }
      float old = *g.v; *g.v = a; computeHome();
      if (!H.ok) { *g.v = old; computeHome(); msg("ERR %s = %.2f leaves no home pose; kept %.2f", g.k, a, old); return; }
      refreshPose(); msg("OK %s = %.2f (SAVE to keep)", g.k, a); return;
    }
    msg("ERR unknown key %s (GEO lists them)", w);
  }
  else if (!strcmp(cmd, "SAVE")) { save(); msg("OK saved"); }
  else if (!strcmp(cmd, "DEFAULTS")) {
    if (anyOn()) { msg("ERR send OFF first: new pulses would make powered servos jump"); return; }
    defaults(); computeHome(); refreshPose(); msg("OK SERVO_TABLE and CAD geometry loaded (SAVE to keep)");
  }
  else if (!strcmp(cmd, "IR")) { sampleIr(); msg("IR %u mV, digital %s, limit %s", irMv, irLow ? "LOW" : "high", limitOn ? "ACTIVE" : "inactive"); }
  else if (!strcmp(cmd, "WIFI")) printWifi();
  else msg("ERR unknown command '%s' (HELP)", cmd);
}

// ---------------- Web ----------------
class StrPrint : public Print {
 public:
  String s;
  size_t write(uint8_t c) override { s += (char)c; return 1; }
  size_t write(const uint8_t *b, size_t n) override { s.concat((const char *)b, n); return n; }
};

static void handleCmd() {
  if (!server.hasArg("c")) { server.send(400, "text/plain", "missing c"); return; }
  String c = server.arg("c"); c.trim();
  char buf[160]; strlcpy(buf, c.c_str(), sizeof buf);
  StrPrint sp; out = &sp; handle(buf); out = &Serial;
  if (c.length()) Serial.printf("[web] %s\n%s", buf, sp.s.c_str());
  server.sendHeader("Cache-Control", "no-store");
  server.send(200, "text/plain; charset=utf-8", sp.s);
}

static void handleState() {
  char j[768]; size_t n = 0;
  auto add = [&](const char *fmt, ...) { if (n >= sizeof j) return; va_list ap; va_start(ap, fmt); int k = vsnprintf(j + n, sizeof j - n, fmt, ap); va_end(ap); if (k > 0) n += k; };
  add("{\"mode\":%d,\"sv\":[", (int)mode);
  for (uint8_t i = 0; i < NCH; i++) add("%s%.2f", i ? "," : "", pos[i]);
  add("],\"us\":[");
  for (uint8_t i = 0; i < NCH; i++) add("%s%.0f", i ? "," : "", att[i] ? outUs[i] : targetUs(i));
  add("],\"att\":[");
  for (uint8_t i = 0; i < NCH; i++) add("%s%d", i ? "," : "", att[i] ? 1 : 0);
  add("],\"raw\":[");
  for (uint8_t i = 0; i < NCH; i++) add("%s%d", i ? "," : "", rawUs[i]);
  add("],\"st\":%d,\"ok\":%d,\"x\":%.2f,\"y\":%.2f,\"z\":%.2f,\"psi\":%.2f,\"grip\":%.2f,\"q\":%u,\"ir\":%u,\"irl\":%d,\"lim\":%d,\"msg\":\"",
      starting() ? 1 : 0, curOk ? 1 : 0, cur.x, cur.y, cur.z, cur.psi, cur.grip, (unsigned)(qCount + (segOn ? 1 : 0)), irMv, irLow ? 1 : 0, limitOn ? 1 : 0);
  for (const char *s = lastMsg.c_str(); *s && n + 6 < sizeof j; s++) { if (*s == '"' || *s == '\\') j[n++] = '\\'; j[n++] = (*s >= 32) ? *s : ' '; }
  if (n + 3 > sizeof j) n = sizeof j - 3;
  j[n++] = '"'; j[n++] = '}'; j[n] = 0;
  server.sendHeader("Cache-Control", "no-store");
  server.send(200, "application/json", j);
}

static void handleConfig() {
  String j = "{\"geo\":{";
  bool first = true;
  for (auto &g : geoKeys) { j += first ? "" : ","; first = false; j += "\"" + String(g.k) + "\":" + String(*g.v, 3); }
  j += "},\"role\":[";
  for (uint8_t i = 0; i < NCH; i++) j += String(i ? "," : "") + String((int)cfg.role[i]);
  j += "],\"type\":[";
  for (uint8_t i = 0; i < NCH; i++) j += String(i ? "," : "") + String((int)cfg.type[i]);
  j += "],\"pin\":[";
  for (uint8_t i = 0; i < NCH; i++) j += String(i ? "," : "") + String((int)PIN[i]);
  j += "],\"cal\":[";
  for (uint8_t i = 0; i < NCH; i++) { const Cal &c = cfg.cal[i];
    j += String(i ? "," : "") + "[" + String(c.u0, 0) + "," + String(c.u90, 0) + "," + String(c.u180, 0) + "," + String((int)c.dir) + "," + String(c.lo, 1) + "," + String(c.hi, 1) + "]"; }
  j += "],\"pts\":[";
  for (uint8_t k = 0; k < NPTS; k++) { j += k ? "," : "";
    if (pointSet[k]) j += "[" + String(points[k].x, 1) + "," + String(points[k].y, 1) + "," + String(points[k].z, 1) + "," + String(points[k].psi, 1) + "," + String(points[k].grip, 1) + "]";
    else j += "null"; }
  j += "],\"speed\":[" + String(cfg.linSpeed, 0) + "," + String(cfg.angSpeed, 0) + "]}";
  server.sendHeader("Cache-Control", "no-store");
  server.send(200, "application/json", j);
}

static void startWifi() {
  WiFi.setHostname(HOSTNAME);
  apMode = true;
  if (strlen(STA_SSID) > 0) {
    Serial.printf("Joining Wi-Fi \"%s\"", STA_SSID);
    WiFi.mode(WIFI_STA); WiFi.setAutoReconnect(true); WiFi.begin(STA_SSID, STA_PASS);
    uint32_t t0 = millis();
    while (WiFi.status() != WL_CONNECTED && millis() - t0 < 10000) { delay(250); Serial.print('.'); }
    Serial.println();
    if (WiFi.status() == WL_CONNECTED) apMode = false; else Serial.println("Could not join; starting own hotspot instead.");
  }
  if (apMode) { WiFi.disconnect(true); WiFi.mode(WIFI_AP); WiFi.softAP(AP_SSID, AP_PASS); }
  WiFi.setSleep(false);
  if (MDNS.begin(HOSTNAME)) MDNS.addService("http", "tcp", 80);
  server.on("/", []() { server.send_P(200, "text/html; charset=utf-8", PAGE_HTML); });
  server.on("/api/cmd", handleCmd);
  server.on("/api/state", handleState);
  server.on("/api/config", handleConfig);
  server.onNotFound([]() { server.send(404, "text/plain", "not found"); });
  server.begin();
  printWifi();
}

// ---------------- Inputs ----------------
static void serviceInputs() {
  static uint32_t last = 0, limChanged = 0; static bool limRaw = false;
  uint32_t now = millis();
  bool r = digitalRead(PIN_LIMIT) == LOW;
  if (r != limRaw) { limRaw = r; limChanged = now; }
  if (r != limitOn && now - limChanged > 20) { limitOn = r; Serial.println(limitOn ? "EVT LIMIT ACTIVE" : "EVT LIMIT INACTIVE"); }
  if (now - last >= 50 && !dwellUntil) { last = now; sampleIr(); }
}

static void serviceSerial() {
  static char buf[160]; static uint8_t n = 0;
  while (Serial.available()) {
    char ch = Serial.read();
    if (ch == '\n' || ch == '\r') { buf[n] = 0; if (n) { out = &Serial; handle(buf); } n = 0; }
    else if (n < sizeof buf - 1) buf[n++] = ch;
  }
}

// ---------------- Setup / loop ----------------
void setup() {
  for (uint8_t i = 0; i < NCH; i++) { pinMode(PIN[i], OUTPUT); digitalWrite(PIN[i], LOW); pos[i] = jTarget[i] = 90; att[i] = false; rawUs[i] = 0; outUs[i] = 0; }
  pinMode(PIN_LED, OUTPUT); digitalWrite(PIN_LED, LOW);
  pinMode(PIN_IR_DO, INPUT_PULLUP); pinMode(PIN_LIMIT, INPUT_PULLUP);
  analogSetPinAttenuation(PIN_IR_AO, ADC_11db);
  Serial.begin(115200); Serial.setTxTimeoutMs(0);
  uint32_t t0 = millis(); while (!Serial && millis() - t0 < 2000) delay(10);
  Serial.println("\n=== Glyph-C3 five-servo arm (IK + Wi-Fi) ===");
  esp_reset_reason_t rr = esp_reset_reason();
  if (rr == ESP_RST_BROWNOUT) Serial.println("Last reset: BROWN-OUT. Power the servos from their own 6 V supply, not USB.");
  else if (rr == ESP_RST_PANIC || rr == ESP_RST_INT_WDT || rr == ESP_RST_TASK_WDT || rr == ESP_RST_WDT) Serial.println("Last reset: crash/watchdog. Servos are limp again.");
  load(); refreshPose();
  if (!H.ok) Serial.println("WARNING: saved geometry has no home pose; send DEFAULTS.");
  Serial.printf("Home: probe %.1f mm ahead of the crank shafts. Servos limp; put the arm in the home pose and send ON.\n", H.py);
  startWifi();
}

void loop() {
  serviceSerial();
  server.handleClient();
  serviceInputs();
  serviceMotion();
}
