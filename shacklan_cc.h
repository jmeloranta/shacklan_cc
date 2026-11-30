#ifndef SHACKLAN_CC_H
#define SHACKLAN_CC_H

#define _GNU_SOURCE
#include <gtk/gtk.h>
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

/* =========================================================================
 * ShackLAN Protocol Constants (NetDefs.pas / v12 Spec)
 * ========================================================================= */
#define ADDR_BROADCAST      0xFA
#define BASE_SWITCH         0x20
#define BASE_BM5            0x28
#define BASE_RELAY_DRIVER   0x30
#define BASE_FOUR_SQUARE    0x70
#define BASE_STACK_MATCH    0x78
#define BASE_DUAL_VERT      0x80
#define BASE_SHARED_APEX    0x98
#define BASE_RELAY_CTRL     0xA8
#define BASE_STACK_MATCH2   0xB0

/* Commands */
#define CMD_TEST_LINK           0x03
#define CMD_SET_DEFAULTS        0x08
#define CMD_SET_SIMPLE_ANT      0x09
#define CMD_GET_SIMPLE_ANT      0x0A
#define CMD_GET_ANT_CONFIG8     0x0B
#define CMD_SET_ANT_CONFIG8     0x0C
#define CMD_SET_RELAY_CONFIG    0x0E
#define CMD_GET_RELAY_CONFIG    0x0F
#define CMD_RADIO_BAND_ANT      0x13
#define CMD_DUAL_RADIO_12       0x14
#define CMD_DUAL_RADIO_34       0x15
#define CMD_GET_VERSION         0x20
#define CMD_GET_FREQ_SEGMENTS   0x22
#define CMD_SET_FREQ_SEGMENT    0x23
#define CMD_GET_SEGMENT_LIMITS  0x28
#define CMD_SET_SEGMENT_LIMITS  0x29
#define CMD_TEST_RELAYS         0x2C
#define CMD_RADIO_ANTENNA       0x35
#define CMD_SET_FOUR_SQUARE     0x40
#define CMD_SET_STACK_MATCH     0x44
#define CMD_SET_SHARED_APEX     0x4A
#define CMD_GET_ANTENNA_NAME    0x4D
#define CMD_SET_ANTENNA_NAME    0x4E
#define CMD_SET_AUTO_MODE       0x53

/* Incoming Messages */
#define MSG_FOUR_SQUARE         0x41
#define MSG_STACK_MATCH         0x45
#define MSG_SHARED_APEX         0x4B
#define MSG_PRODUCT_ID          0x87
#define MSG_DEFAULTS_LOADED     0xA1
#define MSG_SIMPLE_ANT_DATA     0xA2
#define MSG_SIMPLE_ANT_UPDATED  0xA3
#define MSG_COMPLEX_ANT_DATA    0xA4
#define MSG_COMPLEX_ANT_UPDATED 0xA5
#define MSG_RELAY_CONFIG        0xA6
#define MSG_RELAY_CONFIG_UPD    0xA7
#define MSG_SEGMENT_DATA        0xB0
#define MSG_SEGMENT_DATA_UPD    0xB1
#define MSG_RELAY_STATUS        0xC1
#define MSG_BM5_STATUS          0xC4
#define MSG_VERSION             0xCB
#define MSG_ANTENNA_NAME        0xD1
#define MSG_ANTENNA_NAME_UPD    0xD2

/* StackMatch Bitmasks (PB-2 & PB-3) */
#define SM_TOP    0x01
#define SM_MID    0x02
#define SM_TOPMID 0x03
#define SM_BOT    0x04
#define SM_TOPBOT 0x05
#define SM_MIDBOT 0x06
#define SM_ALL    0x05
#define SM_ALL_3  0x07
#define SM_AUX    0x08
#define SM_PHASE  0x10

#define MAX_RADIOS    4
#define MAX_BANDS     12
#define MAX_ANTENNAS  12
#define MAX_OPTIONS   8
#define MAX_SEGMENTS  8
#define MAX_RELAYS    16
#define MAX_UNITS     4

extern const char *BAND_NAMES[MAX_BANDS + 1];

typedef struct {
    int      band;
    int      radio_band;
    uint16_t ant_mask;
    uint16_t rx_mask;
    uint16_t freq_khz;
    bool     auto_mode;
    uint16_t last_mask[MAX_BANDS + 1];
} RadioState;

typedef struct {
    /* Serial & Link */
    int           fd;
    guint         io_watch_id;
    char          rx_line[512];
    size_t        rx_len;
    bool          legacy_baud;
    int           link_timeout_ticks;
    char          saved_port[512];

    /* Station & Hardware State */
    int           current_radio;
    uint8_t       bm5_unit;
    uint8_t       pb2_unit;
    uint8_t       pb3_unit;
    uint8_t       sq4_unit;
    uint8_t       sal_unit;
    bool          macro_mode;
    bool          multi_select;
    int           seq_tick;
    RadioState    radios[MAX_RADIOS + 1];
    uint16_t      relay_mask;
    uint8_t       pb2_status[MAX_UNITS + 1];
    uint8_t       pb3_status[MAX_UNITS + 1];
    uint8_t       sq4_status[MAX_UNITS + 1];
    uint8_t       sal_mode[MAX_UNITS + 1];
    uint8_t       sal_heading[MAX_UNITS + 1];
    char          fw_version[64];
    char          ant_labels[MAX_ANTENNAS][16];

    /* EEPROM Table Caches */
    uint8_t       simple_table[MAX_BANDS + 1];
    uint8_t       complex_table[MAX_RADIOS + 1][MAX_BANDS + 1][MAX_OPTIONS];
    uint16_t      relay_matrix[MAX_RADIOS + 1][MAX_BANDS + 1][MAX_OPTIONS];
    uint16_t      seg_lower[MAX_SEGMENTS + 1];
    uint16_t      seg_upper[MAX_SEGMENTS + 1];

    /* Main Window Widgets */
    GtkWidget     *window;
    GtkWidget     *port_dropdown;
    GtkStringList *port_model;
    GtkWidget     *btn_connect;
    GtkWidget     *btn_legacy;
    GtkWidget     *lbl_link;
    GtkWidget     *lbl_status;
    GtkWidget     *btn_mode;
    GtkWidget     *btn_multi;
    GtkWidget     *btn_auto;
    GtkWidget     *radio_btns[MAX_RADIOS + 1];
    GtkWidget     *band_btns[MAX_BANDS + 1];
    GtkWidget     *ant_btns[MAX_ANTENNAS];
    GtkWidget     *rx_btns[MAX_ANTENNAS];
    GtkWidget     *relay_leds[MAX_RELAYS];
    GtkWidget     *pb2_btns[5];
    GtkWidget     *pb3_btns[8];
    GtkWidget     *sq4_btns[5];
    GtkWidget     *sal_dir_btns[8];
    GtkWidget     *sal_mode_btns[3];
    GtkTextBuffer *log_buf;
    GtkWidget     *log_view;
} AppState;

extern AppState app;

/* protocol.c */
void set_serial_baud(int, bool);
void load_ini_settings(void);
void save_ini_settings(void);
void log_msg(const char *fmt, ...);
void send_raw_frame(const char *frame);
void send_shacklan_cmd(uint8_t dest, uint8_t cmd, const uint8_t *data, size_t len);
void send_radio_state_commands(void);
void scan_serial_ports(void);
int  open_serial_port(const char *dev_label, bool legacy_9600);
gboolean on_serial_io(GIOChannel *source, GIOCondition cond, gpointer data);

/* main.c */
void refresh_ui(void);

/* ui_dialogs.c */
void show_band_table_dialog(GtkWindow *parent);
void show_relay_matrix_dialog(GtkWindow *parent);
void show_segments_dialog(GtkWindow *parent);
void dialogs_on_packet(uint8_t cmd, const uint8_t *payload, size_t plen);

#endif /* SHACKLAN_CC_H */
