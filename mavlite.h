// mavlite: the dozen MAVLink messages this companion needs, and nothing else.
//
// Plain C++ with no Arduino in it, so the same file is compiled on a computer and
// checked there against the reference MAVLink library (tests/test_core.py).
// Sends MAVLink 2; reads MAVLink 1 and 2.
#pragma once
#include <stdint.h>
#include <stddef.h>

namespace mav {

// ---- message numbers --------------------------------------------------------
enum : uint32_t {
  ID_HEARTBEAT = 0, ID_SYS_STATUS = 1, ID_SET_MODE = 11, ID_PARAM_REQUEST_READ = 20,
  ID_PARAM_VALUE = 22, ID_PARAM_SET = 23, ID_RAW_IMU = 27, ID_ATTITUDE = 30,
  ID_LOCAL_POSITION_NED = 32, ID_GLOBAL_POSITION_INT = 33, ID_SET_GPS_GLOBAL_ORIGIN = 48, ID_GPS_GLOBAL_ORIGIN = 49,
  ID_COMMAND_LONG = 76, ID_COMMAND_ACK = 77, ID_SET_ATTITUDE_TARGET = 82, ID_SET_POSITION_TARGET_LOCAL_NED = 84,
  ID_OPTICAL_FLOW = 100, ID_DISTANCE_SENSOR = 132, ID_RANGEFINDER = 173,
  ID_EKF_STATUS_REPORT = 193, ID_EXTENDED_SYS_STATE = 245, ID_STATUSTEXT = 253,
  ID_ESC_TELEMETRY_1_TO_4 = 11030,
};

// ---- numbers from the MAVLink and ArduCopter definitions --------------------
enum : uint16_t {
  CMD_NAV_LAND = 21, CMD_NAV_TAKEOFF = 22, CMD_DO_SET_MODE = 176, CMD_DO_MOTOR_TEST = 209,
  CMD_PREFLIGHT_CALIBRATION = 241, CMD_PREFLIGHT_REBOOT_SHUTDOWN = 246,
  CMD_COMPONENT_ARM_DISARM = 400, CMD_RUN_PREARM_CHECKS = 401,
  CMD_SET_MESSAGE_INTERVAL = 511, CMD_REQUEST_MESSAGE = 512,
  CMD_DO_SEND_BANNER = 42428, CMD_ACCELCAL_VEHICLE_POS = 42429,
};
enum : uint8_t { RESULT_ACCEPTED = 0, RESULT_IN_PROGRESS = 5 };
enum : uint8_t { PARAM_TYPE_REAL32 = 9 };
enum : uint32_t {             // ArduCopter flight modes (custom_mode)
  MODE_STABILIZE = 0, MODE_ALT_HOLD = 2, MODE_AUTO = 3, MODE_GUIDED = 4, MODE_LOITER = 5,
  MODE_RTL = 6, MODE_LAND = 9, MODE_POSHOLD = 16, MODE_BRAKE = 17, MODE_GUIDED_NOGPS = 20, MODE_FLOWHOLD = 22,
};
enum : uint32_t {             // SYS_STATUS: one bit a sensor in "present", "enabled" and "healthy"
  SENSOR_OPTICAL_FLOW = 0x40, SENSOR_LASER_POSITION = 0x100, SENSOR_PREARM_CHECK = 0x10000000,
};
enum : uint8_t { BASE_MODE_CUSTOM = 1, BASE_MODE_ARMED = 128 };
enum : uint8_t { STATE_STANDBY = 3, STATE_ACTIVE = 4, STATE_CRITICAL = 5, STATE_EMERGENCY = 6 };
enum : uint8_t { LANDED_UNDEFINED = 0, LANDED_ON_GROUND = 1, LANDED_IN_AIR = 2, LANDED_TAKEOFF = 3, LANDED_LANDING = 4 };
enum : uint16_t {             // EKF_STATUS_REPORT.flags
  EKF_ATTITUDE = 1, EKF_VELOCITY_HORIZ = 2, EKF_VELOCITY_VERT = 4, EKF_POS_HORIZ_REL = 8,
  EKF_POS_HORIZ_ABS = 16, EKF_POS_VERT_ABS = 32, EKF_POS_VERT_AGL = 64, EKF_CONST_POS_MODE = 128,
  EKF_PRED_POS_HORIZ_REL = 256, EKF_PRED_POS_HORIZ_ABS = 512, EKF_UNINITIALIZED = 1024,
};
enum : uint8_t { FRAME_LOCAL_NED = 1, FRAME_BODY_NED = 8, FRAME_BODY_OFFSET_NED = 9 };
// SET_POSITION_TARGET_LOCAL_NED.type_mask: use velocity and yaw rate, ignore the rest
static const uint16_t MASK_VEL_YAWRATE = 0x05C7;
static const float FORCE_DISARM_MAGIC = 21196.0f;
// SET_ATTITUDE_TARGET.type_mask: use the attitude and the thrust field, ignore all three body rates.
// (ArduCopter 4.7.3 takes the rates all or none: one or two of them given, and it holds position instead.)
static const uint8_t MASK_ATTITUDE_THRUST = 0x07;

// ---- one message, as received or to be sent ---------------------------------
struct Msg {
  uint32_t id = 0;
  uint8_t sysid = 0, compid = 0, seq = 0;
  uint8_t len = 0;            // payload bytes that came (before zero filling)
  uint8_t payload[255];       // always zero filled up to 255

  // little-endian field access by byte offset
  uint8_t  u8(int o) const { return payload[o]; }
  int8_t   i8(int o) const { return (int8_t)payload[o]; }
  uint16_t u16(int o) const { return (uint16_t)(payload[o] | (payload[o + 1] << 8)); }
  int16_t  i16(int o) const { return (int16_t)u16(o); }
  uint32_t u32(int o) const {
    return (uint32_t)payload[o] | ((uint32_t)payload[o + 1] << 8) |
           ((uint32_t)payload[o + 2] << 16) | ((uint32_t)payload[o + 3] << 24);
  }
  int32_t  i32(int o) const { return (int32_t)u32(o); }
  float    f32(int o) const;
  void put_u8(int o, uint8_t v) { payload[o] = v; }
  void put_u16(int o, uint16_t v) { payload[o] = v & 0xFF; payload[o + 1] = v >> 8; }
  void put_u32(int o, uint32_t v) { for (int i = 0; i < 4; i++) payload[o + i] = (v >> (8 * i)) & 0xFF; }
  void put_i32(int o, int32_t v) { put_u32(o, (uint32_t)v); }
  void put_f32(int o, float v);
  void clear(uint32_t msgid, uint8_t full_len);
};

// The checksum seed and the full payload length of a message, or false if this
// file does not know the message (such frames are skipped, not errors).
bool msg_info(uint32_t id, uint8_t *crc_extra, uint8_t *full_len);

uint16_t crc_x25(const uint8_t *p, size_t n, uint16_t crc = 0xFFFF);

// ---- reading -----------------------------------------------------------------
class Parser {
 public:
  // Feed one byte.  Returns true when `out` holds a whole, checked message.
  bool feed(uint8_t c, Msg *out);
  uint32_t good = 0, bad_crc = 0, unknown = 0;
 private:
  enum { IDLE, HEAD, BODY } st = IDLE;
  bool v2 = false;
  uint8_t head[10];
  uint8_t body[255 + 2 + 13];
  int need = 0, have = 0, body_need = 0;
};

// ---- writing -----------------------------------------------------------------
// Writes a MAVLink 2 frame for `m` into `out` (at least 280 bytes) and returns
// its length.  Trailing zero bytes of the payload are left out, as the protocol asks.
int pack(const Msg &m, uint8_t sysid, uint8_t compid, uint8_t seq, uint8_t *out);

// message builders (they fill a Msg; pack() makes the bytes)
void make_heartbeat(Msg *m);
void make_set_mode(Msg *m, uint8_t target_sys, uint32_t custom_mode);
void make_command_long(Msg *m, uint8_t target_sys, uint8_t target_comp, uint16_t cmd,
                       float p1 = 0, float p2 = 0, float p3 = 0, float p4 = 0,
                       float p5 = 0, float p6 = 0, float p7 = 0);
void make_velocity_body(Msg *m, uint32_t time_ms, uint8_t target_sys, uint8_t target_comp,
                        float vx_fwd, float vy_right, float vz_down, float yaw_rate);
// An attitude to hold (radians: roll right side down, pitch nose up, yaw clockwise from north) and the
// thrust field. ArduCopter in a guided mode reads that field as a climb rate unless its GUID_OPTIONS
// say otherwise: 0.5 holds the height, 1 climbs at WP_SPD_UP, 0 descends at WP_SPD_DN.
void make_attitude_target(Msg *m, uint32_t time_ms, uint8_t target_sys, uint8_t target_comp,
                          float roll, float pitch, float yaw, float thrust);
void make_set_origin(Msg *m, uint8_t target_sys, int32_t lat_e7, int32_t lon_e7, int32_t alt_mm);
// a setting, by its name (16 characters at most): ask for it, or set it. The board answers both
// with PARAM_VALUE. (ArduPilot takes a setting's type from its own table, not from the message.)
void make_param_request_read(Msg *m, uint8_t target_sys, uint8_t target_comp, const char *name);
void make_param_set(Msg *m, uint8_t target_sys, uint8_t target_comp, const char *name, float value,
                    uint8_t type = PARAM_TYPE_REAL32);
// PARAM_VALUE's name, closed with a zero (out: 17 bytes)
void param_name(const Msg &m, char *out);

}  // namespace mav
