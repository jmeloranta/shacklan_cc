#ifndef SHACKLAN_CC_H
#define SHACKLAN_CC_H

#include <gtk/gtk.h>
#include "protocol.h"

typedef struct {
    /* Serial Watch & Persistence */
    guint         io_watch_id;
    char          saved_port[SL_PORT_LEN];
    bool          auto_connect;
    bool          multi_select;

    /* Equipment Panel Visibility Flags */
    bool          show_rx;
    bool          show_pb2;
    bool          show_pb3;
    bool          show_sq4;
    bool          show_sal;
    bool          show_dv;

    /* Main Window Widgets */
    GtkWidget     *window;
    GtkWidget     *port_dropdown;
    GtkStringList *port_model;
    GtkWidget     *btn_connect;
    GtkWidget     *btn_legacy;
    GtkWidget     *chk_autoconnect;
    GtkWidget     *lbl_link;
    GtkWidget     *lbl_status;
    GtkWidget     *btn_mode;
    GtkWidget     *btn_multi;
    GtkWidget     *btn_auto;
    GtkWidget     *radio_btns[SL_MAX_RADIOS + 1];
    GtkWidget     *band_btns[SL_MAX_BANDS + 1];
    GtkWidget     *ant_btns[SL_MAX_ANTENNAS];
    GtkWidget     *rx_btns[SL_MAX_ANTENNAS];
    GtkWidget     *relay_leds[SL_MAX_RELAYS];
    GtkWidget     *pb2_btns[SL_PB2_COUNT];
    GtkWidget     *pb3_btns[SL_PB3_COUNT];
    GtkWidget     *sq4_btns[SL_SQ4_COUNT];
    GtkWidget     *dv_btns[SL_DV_COUNT];
    GtkWidget     *sal_dir_btns[SL_SAL_DIRS];
    GtkWidget     *sal_mode_btns[SL_SAL_MODES];

    /* Collapsible Equipment Frames */
    GtkWidget     *rx_frame;
    GtkWidget     *pb2_frame;
    GtkWidget     *pb3_frame;
    GtkWidget     *sq4_frame;
    GtkWidget     *sal_frame;
    GtkWidget     *dv_frame;

    GtkTextBuffer *log_buf;
    GtkWidget     *log_view;
} UiState;

extern UiState ui;

/* main.c */
void load_ini_settings(void);
void save_ini_settings(void);
void log_msg(const char *fmt, ...);
void refresh_ui(void);

/* ui_dialogs.c */
void show_band_table_dialog(GtkWindow *parent);
void show_relay_matrix_dialog(GtkWindow *parent);
void show_segments_dialog(GtkWindow *parent);
void dialogs_on_packet(uint8_t src, uint8_t cmd, const uint8_t *payload, size_t len);

#endif /* SHACKLAN_CC_H */
