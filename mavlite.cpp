#include "mavlite.h"
#include <math.h>
#include <string.h>

namespace mav {

float Msg::f32(int o) const {
  uint32_t v = u32(o);
  float f;
  memcpy(&f, &v, 4);
  return f;
}

void Msg::put_f32(int o, float v) {
  uint32_t u;
  memcpy(&u, &v, 4);
  put_u32(o, u);
}

void Msg::clear(uint32_t msgid, uint8_t full_len) {
  id = msgid;
  len = full_len;
  memset(payload, 0, sizeof(payload));
}

// id, checksum seed, full payload length (with MAVLink 2 extensions)
struct Info { uint32_t id; uint8_t crc; uint8_t len; };
static const Info TABLE[] = {
  {ID_HEARTBEAT, 50, 9},
  {ID_SYS_STATUS, 124, 43},
  {ID_SET_MODE, 89, 6},
  {ID_PARAM_REQUEST_READ, 214, 20},
  {ID_PARAM_VALUE, 220, 25},
  {ID_PARAM_SET, 168, 23},
  {ID_RAW_IMU, 144, 29},
  {ID_ATTITUDE, 39, 28},
  {ID_LOCAL_POSITION_NED, 185, 28},
  {ID_GLOBAL_POSITION_INT, 104, 28},
  {ID_SET_GPS_GLOBAL_ORIGIN, 41, 21},
  {ID_GPS_GLOBAL_ORIGIN, 39, 20},
  {ID_COMMAND_LONG, 152, 33},
  {ID_COMMAND_ACK, 143, 10},
  {ID_SET_ATTITUDE_TARGET, 49, 39},
  {ID_SET_POSITION_TARGET_LOCAL_NED, 143, 53},
  {ID_OPTICAL_FLOW, 175, 34},
  {ID_DISTANCE_SENSOR, 85, 39},
  {ID_RANGEFINDER, 83, 8},
  {ID_EKF_STATUS_REPORT, 71, 26},
  {ID_EXTENDED_SYS_STATE, 130, 2},
  {ID_STATUSTEXT, 83, 54},
  {ID_ESC_TELEMETRY_1_TO_4, 144, 44},
};

bool msg_info(uint32_t id, uint8_t *crc_extra, uint8_t *full_len) {
  for (size_t i = 0; i < sizeof(TABLE) / sizeof(TABLE[0]); i++) {
    if (TABLE[i].id == id) {
      if (crc_extra) *crc_extra = TABLE[i].crc;
      if (full_len) *full_len = TABLE[i].len;
      return true;
    }
  }
  return false;
}

uint16_t crc_x25(const uint8_t *p, size_t n, uint16_t crc) {
  while (n--) {
    uint8_t t = *p++ ^ (uint8_t)(crc & 0xFF);
    t ^= (uint8_t)(t << 4);
    crc = (uint16_t)((crc >> 8) ^ ((uint16_t)t << 8) ^ ((uint16_t)t << 3) ^ (t >> 4));
  }
  return crc;
}

bool Parser::feed(uint8_t c, Msg *out) {
  switch (st) {
    case IDLE:
      if (c == 0xFD || c == 0xFE) {
        v2 = (c == 0xFD);
        need = v2 ? 9 : 5;          // header bytes after the start byte
        have = 0;
        st = HEAD;
      }
      return false;
    case HEAD:
      head[have++] = c;
      if (have < need) return false;
      // head[0] is the payload length in both versions
      body_need = head[0] + 2;
      if (v2 && (head[1] & 0x01)) body_need += 13;      // a signed frame: skip its signature
      if (v2 && (head[1] & 0xFE)) { st = IDLE; return false; }   // flags this reader does not know
      have = 0;
      st = BODY;
      return false;
    case BODY: {
      body[have++] = c;
      if (have < body_need) return false;
      st = IDLE;
      uint8_t plen = head[0];
      uint32_t id = v2 ? ((uint32_t)head[6] | ((uint32_t)head[7] << 8) | ((uint32_t)head[8] << 16))
                       : head[4];
      uint8_t extra, full;
      if (!msg_info(id, &extra, &full)) { unknown++; return false; }
      uint16_t crc = crc_x25(head, (size_t)need);
      crc = crc_x25(body, plen, crc);
      crc = crc_x25(&extra, 1, crc);
      uint16_t got = (uint16_t)(body[plen] | (body[plen + 1] << 8));
      if (crc != got) { bad_crc++; return false; }
      out->id = id;
      out->len = plen;
      out->seq = v2 ? head[3] : head[1];
      out->sysid = v2 ? head[4] : head[2];
      out->compid = v2 ? head[5] : head[3];
      memset(out->payload, 0, sizeof(out->payload));
      memcpy(out->payload, body, plen);
      good++;
      return true;
    }
  }
  return false;
}

int pack(const Msg &m, uint8_t sysid, uint8_t compid, uint8_t seq, uint8_t *out) {
  uint8_t extra = 0, full = 0;
  if (!msg_info(m.id, &extra, &full)) return 0;
  uint8_t len = full;
  while (len > 1 && m.payload[len - 1] == 0) len--;      // MAVLink 2: no trailing zeros
  out[0] = 0xFD;
  out[1] = len;
  out[2] = 0;            // incompatibility flags
  out[3] = 0;            // compatibility flags
  out[4] = seq;
  out[5] = sysid;
  out[6] = compid;
  out[7] = m.id & 0xFF;
  out[8] = (m.id >> 8) & 0xFF;
  out[9] = (m.id >> 16) & 0xFF;
  memcpy(out + 10, m.payload, len);
  uint16_t crc = crc_x25(out + 1, 9);
  crc = crc_x25(m.payload, len, crc);
  crc = crc_x25(&extra, 1, crc);
  out[10 + len] = crc & 0xFF;
  out[11 + len] = crc >> 8;
  return 12 + len;
}

void make_heartbeat(Msg *m) {
  m->clear(ID_HEARTBEAT, 9);
  m->put_u32(0, 0);        // custom_mode
  m->put_u8(4, 6);         // type: a ground control station, which is what the
                           // flight controller's "GCS failsafe" listens for
  m->put_u8(5, 8);         // autopilot: none
  m->put_u8(6, 0);         // base_mode
  m->put_u8(7, STATE_ACTIVE);
  m->put_u8(8, 3);         // MAVLink version
}

void make_set_mode(Msg *m, uint8_t target_sys, uint32_t custom_mode) {
  m->clear(ID_SET_MODE, 6);
  m->put_u32(0, custom_mode);
  m->put_u8(4, target_sys);
  m->put_u8(5, BASE_MODE_CUSTOM);
}

void make_command_long(Msg *m, uint8_t target_sys, uint8_t target_comp, uint16_t cmd,
                       float p1, float p2, float p3, float p4, float p5, float p6, float p7) {
  m->clear(ID_COMMAND_LONG, 33);
  const float p[7] = {p1, p2, p3, p4, p5, p6, p7};
  for (int i = 0; i < 7; i++) m->put_f32(4 * i, p[i]);
  m->put_u16(28, cmd);
  m->put_u8(30, target_sys);
  m->put_u8(31, target_comp);
  m->put_u8(32, 0);        // confirmation
}

void make_velocity_body(Msg *m, uint32_t time_ms, uint8_t target_sys, uint8_t target_comp,
                        float vx_fwd, float vy_right, float vz_down, float yaw_rate) {
  m->clear(ID_SET_POSITION_TARGET_LOCAL_NED, 53);
  m->put_u32(0, time_ms);
  m->put_f32(16, vx_fwd);
  m->put_f32(20, vy_right);
  m->put_f32(24, vz_down);
  m->put_f32(44, yaw_rate);
  m->put_u16(48, MASK_VEL_YAWRATE);
  m->put_u8(50, target_sys);
  m->put_u8(51, target_comp);
  m->put_u8(52, FRAME_BODY_OFFSET_NED);
}

void make_attitude_target(Msg *m, uint32_t time_ms, uint8_t target_sys, uint8_t target_comp,
                          float roll, float pitch, float yaw, float thrust) {
  m->clear(ID_SET_ATTITUDE_TARGET, 39);
  float cr = cosf(roll * 0.5f), sr = sinf(roll * 0.5f), cp = cosf(pitch * 0.5f), sp = sinf(pitch * 0.5f);
  float cy = cosf(yaw * 0.5f), sy = sinf(yaw * 0.5f);
  m->put_u32(0, time_ms);
  m->put_f32(4, cr * cp * cy + sr * sp * sy);       // w, x, y, z
  m->put_f32(8, sr * cp * cy - cr * sp * sy);
  m->put_f32(12, cr * sp * cy + sr * cp * sy);
  m->put_f32(16, cr * cp * sy - sr * sp * cy);
  m->put_f32(32, thrust);
  m->put_u8(36, target_sys);
  m->put_u8(37, target_comp);
  m->put_u8(38, MASK_ATTITUDE_THRUST);
}

void make_set_origin(Msg *m, uint8_t target_sys, int32_t lat_e7, int32_t lon_e7, int32_t alt_mm) {
  m->clear(ID_SET_GPS_GLOBAL_ORIGIN, 21);
  m->put_i32(0, lat_e7);
  m->put_i32(4, lon_e7);
  m->put_i32(8, alt_mm);
  m->put_u8(12, target_sys);
}

// a setting's name in its 16 bytes, zero filled (not closed when it has all 16)
static void put_name(Msg *m, int o, const char *name) {
  for (int i = 0; i < 16 && name && name[i]; i++) m->payload[o + i] = (uint8_t)name[i];
}

void make_param_request_read(Msg *m, uint8_t target_sys, uint8_t target_comp, const char *name) {
  m->clear(ID_PARAM_REQUEST_READ, 20);
  m->put_u16(0, 0xFFFF);   // param_index -1: by name
  m->put_u8(2, target_sys);
  m->put_u8(3, target_comp);
  put_name(m, 4, name);
}

void make_param_set(Msg *m, uint8_t target_sys, uint8_t target_comp, const char *name, float value, uint8_t type) {
  m->clear(ID_PARAM_SET, 23);
  m->put_f32(0, value);
  m->put_u8(4, target_sys);
  m->put_u8(5, target_comp);
  put_name(m, 6, name);
  m->put_u8(22, type);
}

void param_name(const Msg &m, char *out) {
  memcpy(out, m.payload + 8, 16);
  out[16] = 0;
}

}  // namespace mav
