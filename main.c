#include "shacklan_cc.h"
#include <stdio.h>
#include <string.h>
#include <stdarg.h>
#include <unistd.h>
#include <errno.h>

#define SL_IDX_0 0
#define SL_IDX_1 1
#define SL_IDX_2 2
#define SL_IDX_3 3
#define SL_IDX_4 4
#define SL_IDX_5 5
#define SL_IDX_6 6
#define SL_IDX_7 7

UiState ui;

static const char *APP_CSS =
    "window { background-color: #2b2b2b; color: #f2f2f2; }"
    "frame > label, frame > box > label { color: #90d0ff; font-weight: bold; }"
    "button.cc-btn { background-image: linear-gradient(to bottom, #707070, #484848); "
    "  color: #ffffff; border: 1px solid #999999; border-radius: 6px; font-weight: bold; min-height: 32px; }"
    "button.cc-btn:hover { filter: brightness(1.12); }"
    "button.cc-radio-active { background-image: linear-gradient(to bottom, #ffe64d, #b89b00); color: #111111; }"
    "button.cc-green { background-image: linear-gradient(to bottom, #66dd66, #1e881e); color: #ffffff; }"
    "button.cc-blue { background-image: linear-gradient(to bottom, #55aaff, #1b5ea8); color: #ffffff; }"
    "button.cc-orange { background-image: linear-gradient(to bottom, #ffaa44, #c46200); color: #111111; }"
    "button.cc-red { background-image: linear-gradient(to bottom, #ff6666, #a81818); color: #ffffff; }"
    "button.cc-ctrl { background-image: linear-gradient(to bottom, #88ccff, #2255aa); color: #ffffff; }"
    ".status-pill { padding: 4px 10px; border-radius: 6px; font-weight: bold; background: #992222; color: #fff; }"
    ".status-ok { background: #1e881e; color: #fff; }"
    ".led-off { background-color: #555555; border: 1px solid #888; border-radius: 4px; color: #ddd; font-size: 11px; }"
    ".led-on { background-color: #ffea00; border: 1px solid #fff; border-radius: 4px; color: #111; font-weight: bold; font-size: 11px; }"
    "textview { font-family: monospace; font-size: 12px; }";

static char *get_ini_path(void) {
    const char *cfg = g_get_user_config_dir();
    char *dir = g_build_filename(cfg, "shacklan_cc", NULL);
    g_mkdir_with_parents(dir, 0755);
    char *path = g_build_filename(dir, "shacklan_cc.ini", NULL);
    g_free(dir);
    return path;
}

void load_ini_settings(void) {
    ui.show_rx  = true;
    ui.show_pb2 = true;
    ui.show_pb3 = true;
    ui.show_sq4 = true;
    ui.show_sal = true;
    ui.show_dv  = true;

    char *path = get_ini_path();
    GKeyFile *kf = g_key_file_new();
    if (g_key_file_load_from_file(kf, path, G_KEY_FILE_NONE, NULL)) {
        ui.auto_connect = g_key_file_get_boolean(kf, "Comm", "AutoConnect", NULL);
        char *port = g_key_file_get_string(kf, "Comm", "UsbPort", NULL);
        if (port) {
            snprintf(ui.saved_port, sizeof(ui.saved_port), "%s", port);
            g_free(port);
        }
        sl_state.legacy_baud = g_key_file_get_boolean(kf, "Comm", "Legacy", NULL);
        sl_state.macro_mode  = g_key_file_get_boolean(kf, "Main", "MacroMode", NULL);

        int unit = g_key_file_get_integer(kf, "Main", "BM5Unit", NULL);
        if (unit >= 1 && unit <= SL_MAX_UNITS) sl_state.bm5_unit = (uint8_t)unit;

        int u_pb2 = g_key_file_get_integer(kf, "Main", "PB2Unit", NULL);
        if (u_pb2 >= 1 && u_pb2 <= SL_MAX_UNITS) sl_state.pb2_unit = (uint8_t)u_pb2;

        int u_pb3 = g_key_file_get_integer(kf, "Main", "PB3Unit", NULL);
        if (u_pb3 >= 1 && u_pb3 <= SL_MAX_UNITS) sl_state.pb3_unit = (uint8_t)u_pb3;

        int u_sq4 = g_key_file_get_integer(kf, "Main", "SQ4Unit", NULL);
        if (u_sq4 >= 1 && u_sq4 <= SL_MAX_UNITS) sl_state.sq4_unit = (uint8_t)u_sq4;

        int u_sal = g_key_file_get_integer(kf, "Main", "SALUnit", NULL);
        if (u_sal >= 1 && u_sal <= SL_MAX_UNITS) sl_state.sal_unit = (uint8_t)u_sal;

        int u_dv = g_key_file_get_integer(kf, "Main", "DVUnit", NULL);
        if (u_dv >= 1 && u_dv <= SL_MAX_UNITS) sl_state.dv_unit = (uint8_t)u_dv;

        int u_rc16 = g_key_file_get_integer(kf, "Main", "RC16Unit", NULL);
        if (u_rc16 >= 1 && u_rc16 <= 5) sl_state.rc16_unit = (uint8_t)u_rc16;

        if (g_key_file_has_key(kf, "Panels", "ShowRX", NULL))
            ui.show_rx = g_key_file_get_boolean(kf, "Panels", "ShowRX", NULL);
        if (g_key_file_has_key(kf, "Panels", "ShowPB2", NULL))
            ui.show_pb2 = g_key_file_get_boolean(kf, "Panels", "ShowPB2", NULL);
        if (g_key_file_has_key(kf, "Panels", "ShowPB3", NULL))
            ui.show_pb3 = g_key_file_get_boolean(kf, "Panels", "ShowPB3", NULL);
        if (g_key_file_has_key(kf, "Panels", "ShowSQ4", NULL))
            ui.show_sq4 = g_key_file_get_boolean(kf, "Panels", "ShowSQ4", NULL);
        if (g_key_file_has_key(kf, "Panels", "ShowSAL", NULL))
            ui.show_sal = g_key_file_get_boolean(kf, "Panels", "ShowSAL", NULL);
        if (g_key_file_has_key(kf, "Panels", "ShowDV", NULL))
            ui.show_dv = g_key_file_get_boolean(kf, "Panels", "ShowDV", NULL);

        for (int i = 0; i < SL_MAX_ANTENNAS; i++) {
            char key[SL_STR_LEN];
            snprintf(key, sizeof(key), "Ant_%d", i + 1);
            char *nm = g_key_file_get_string(kf, "Antennas", key, NULL);
            if (nm && nm[SL_IDX_0] != '\0') {
                snprintf(sl_state.ant_labels[i], sizeof(sl_state.ant_labels[i]), "%s", nm);
            }
            g_free(nm);
        }
    }
    g_key_file_free(kf);
    g_free(path);
}

void save_ini_settings(void) {
    char *path = get_ini_path();
    GKeyFile *kf = g_key_file_new();
    g_key_file_set_boolean(kf, "Comm", "AutoConnect", ui.auto_connect);
    g_key_file_set_string(kf, "Comm", "UsbPort", ui.saved_port);
    g_key_file_set_boolean(kf, "Comm", "Legacy", sl_state.legacy_baud);
    g_key_file_set_boolean(kf, "Main", "MacroMode", sl_state.macro_mode);
    g_key_file_set_integer(kf, "Main", "BM5Unit", sl_state.bm5_unit);
    g_key_file_set_integer(kf, "Main", "PB2Unit", sl_state.pb2_unit);
    g_key_file_set_integer(kf, "Main", "PB3Unit", sl_state.pb3_unit);
    g_key_file_set_integer(kf, "Main", "SQ4Unit", sl_state.sq4_unit);
    g_key_file_set_integer(kf, "Main", "SALUnit", sl_state.sal_unit);
    g_key_file_set_integer(kf, "Main", "DVUnit", sl_state.dv_unit);
    g_key_file_set_integer(kf, "Main", "RC16Unit", sl_state.rc16_unit);

    g_key_file_set_boolean(kf, "Panels", "ShowRX", ui.show_rx);
    g_key_file_set_boolean(kf, "Panels", "ShowPB2", ui.show_pb2);
    g_key_file_set_boolean(kf, "Panels", "ShowPB3", ui.show_pb3);
    g_key_file_set_boolean(kf, "Panels", "ShowSQ4", ui.show_sq4);
    g_key_file_set_boolean(kf, "Panels", "ShowSAL", ui.show_sal);
    g_key_file_set_boolean(kf, "Panels", "ShowDV", ui.show_dv);

    for (int i = 0; i < SL_MAX_ANTENNAS; i++) {
        char key[SL_STR_LEN];
        snprintf(key, sizeof(key), "Ant_%d", i + 1);
        g_key_file_set_string(kf, "Antennas", key, sl_state.ant_labels[i]);
    }
    g_key_file_save_to_file(kf, path, NULL);
    g_key_file_free(kf);
    g_free(path);
}

void log_msg(const char *fmt, ...) {
    if (!ui.log_buf) return;
    char buf[SL_LOG_LEN];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);

    GtkTextIter end;
    gtk_text_buffer_get_end_iter(ui.log_buf, &end);
    gtk_text_buffer_insert(ui.log_buf, &end, buf, -1);
    gtk_text_buffer_insert(ui.log_buf, &end, "\n", 1);

    int lines = gtk_text_buffer_get_line_count(ui.log_buf);
    if (lines > 150) {
        GtkTextIter start, trim;
        gtk_text_buffer_get_start_iter(ui.log_buf, &start);
        gtk_text_buffer_get_iter_at_line(ui.log_buf, &trim, lines - 150);
        gtk_text_buffer_delete(ui.log_buf, &start, &trim);
    }
    if (ui.log_view) {
        gtk_text_buffer_get_end_iter(ui.log_buf, &end);
        gtk_text_view_scroll_to_iter(GTK_TEXT_VIEW(ui.log_view), &end, 0.0, FALSE, 0.0, 0.0);
    }
}

static void set_btn_style(GtkWidget *w, const char *style_class) {
    const char *classes[] = {
        "cc-radio-active", "cc-green", "cc-blue", "cc-orange", "cc-red", "cc-ctrl", NULL
    };
    for (int i = 0; classes[i]; i++) {
        gtk_widget_remove_css_class(w, classes[i]);
    }
    if (style_class) {
        gtk_widget_add_css_class(w, style_class);
    }
}

static bool is_band_conflict(int radio, int band) {
    if (band <= 0) return false;
    for (int i = 1; i <= SL_MAX_RADIOS; i++) {
        if (i != radio && sl_state.radios[i].band == band) return true;
    }
    return false;
}

static void apply_panel_visibility(void) {
    if (ui.rx_frame)  gtk_widget_set_visible(ui.rx_frame, ui.show_rx);
    if (ui.pb2_frame) gtk_widget_set_visible(ui.pb2_frame, ui.show_pb2);
    if (ui.pb3_frame) gtk_widget_set_visible(ui.pb3_frame, ui.show_pb3);
    if (ui.sq4_frame) gtk_widget_set_visible(ui.sq4_frame, ui.show_sq4);
    if (ui.sal_frame) gtk_widget_set_visible(ui.sal_frame, ui.show_sal);
    if (ui.dv_frame)  gtk_widget_set_visible(ui.dv_frame, ui.show_dv);
}

void refresh_ui(void) {
    int r = sl_state.current_radio;
    SlRadioState *rs = &sl_state.radios[r];

    /* Radio selector buttons */
    for (int i = 1; i <= SL_MAX_RADIOS; i++) {
        if (is_band_conflict(i, sl_state.radios[i].band)) {
            set_btn_style(ui.radio_btns[i], "cc-red");
        } else if (i == r) {
            set_btn_style(ui.radio_btns[i], "cc-radio-active");
        } else {
            set_btn_style(ui.radio_btns[i], NULL);
        }
    }

    /* Mode, Auto, Multi-Select */
    set_btn_style(ui.btn_auto, rs->auto_mode ? "cc-green" : "cc-red");
    gtk_button_set_label(GTK_BUTTON(ui.btn_mode), sl_state.macro_mode ? "Mode: Macro" : "Mode: Direct");
    set_btn_style(ui.btn_mode, sl_state.macro_mode ? "cc-blue" : "cc-orange");
    gtk_widget_set_sensitive(ui.btn_multi, sl_state.macro_mode);
    set_btn_style(ui.btn_multi, (sl_state.macro_mode && ui.multi_select) ? "cc-red" : NULL);

    /* Band buttons */
    for (int b = 1; b <= SL_MAX_BANDS; b++) {
        if (rs->band == b) {
            if (is_band_conflict(r, b)) {
                set_btn_style(ui.band_btns[b], "cc-red");
            } else {
                set_btn_style(ui.band_btns[b], rs->auto_mode ? "cc-green" : "cc-blue");
            }
        } else {
            set_btn_style(ui.band_btns[b], NULL);
	}
    }
    /* 12-Slot Main & RX Antenna Buttons */
    for (int a = 0; a < SL_MAX_ANTENNAS; a++) {
      gtk_button_set_label(GTK_BUTTON(ui.ant_btns[a]), sl_state.ant_labels[a]);
      gtk_button_set_label(GTK_BUTTON(ui.rx_btns[a]), sl_state.ant_labels[a]);
      bool active = (rs->ant_mask & (1U << a)) != 0;
      set_btn_style(ui.ant_btns[a], active ? "cc-orange" : NULL);
      bool rx_active = (rs->rx_mask & (1U << a)) != 0;
      set_btn_style(ui.rx_btns[a], rx_active ? "cc-radio-active" : NULL);
    }
    /* 16-Relay LED Bar */
    for (int i = 0; i < SL_MAX_RELAYS; i++) {
      bool on = (sl_state.relay_mask & (1U << i)) != 0;
      gtk_widget_remove_css_class(ui.relay_leds[i], on ? "led-off" : "led-on");
      gtk_widget_add_css_class(ui.relay_leds[i], on ? "led-on" : "led-off");
    }
    /* StackMatch II */
    uint8_t pb2_st = sl_state.pb2_status[sl_state.pb2_unit];
    set_btn_style(ui.pb2_btns[SL_IDX_0], (pb2_st & SL_SM_TOP) ? "cc-ctrl" : NULL);
    set_btn_style(ui.pb2_btns[SL_IDX_1], (pb2_st & SL_SM_BOT) ? "cc-ctrl" : NULL);
    set_btn_style(ui.pb2_btns[SL_IDX_2], ((pb2_st & SL_SM_ALL) == SL_SM_ALL) ? "cc-ctrl" : NULL);
    set_btn_style(ui.pb2_btns[SL_IDX_3], (pb2_st & SL_SM_PHASE) ? "cc-radio-active" : NULL);
    set_btn_style(ui.pb2_btns[SL_IDX_4], (pb2_st & SL_SM_AUX) ? "cc-radio-active" : NULL);
    /* StackMatch III */
    uint8_t pb3_st = sl_state.pb3_status[sl_state.pb3_unit];
    uint8_t pb3_ants = pb3_st & 0x07;
    set_btn_style(ui.pb3_btns[SL_IDX_0], (pb3_st & SL_SM_TOP) ? "cc-ctrl" : NULL);
    set_btn_style(ui.pb3_btns[SL_IDX_1], (pb3_st & SL_SM_MID) ? "cc-ctrl" : NULL);
    set_btn_style(ui.pb3_btns[SL_IDX_2], (pb3_st & SL_SM_BOT) ? "cc-ctrl" : NULL);
    set_btn_style(ui.pb3_btns[SL_IDX_3], (pb3_ants == SL_SM_TOPMID) ? "cc-ctrl" : NULL);
    set_btn_style(ui.pb3_btns[SL_IDX_4], (pb3_ants == SL_SM_TOPBOT) ? "cc-ctrl" : NULL);
    set_btn_style(ui.pb3_btns[SL_IDX_5], (pb3_ants == SL_SM_MIDBOT) ? "cc-ctrl" : NULL);
    set_btn_style(ui.pb3_btns[SL_IDX_6], (pb3_ants == SL_SM_ALL_3) ? "cc-ctrl" : NULL);
    set_btn_style(ui.pb3_btns[SL_IDX_7], (pb3_st & SL_SM_AUX) ? "cc-radio-active" : NULL);
    /* 4-Square */
    uint8_t sq4_st = sl_state.sq4_status[sl_state.sq4_unit];
    for (int i = 0; i < SL_SQ4_COUNT; i++) {
      set_btn_style(ui.sq4_btns[i], (sq4_st == (uint8_t)(i + 1)) ? "cc-ctrl" : NULL);
    }
    /* Dual Verticals ($80: 0=Off, 1=East, 2=West, 3=Broadside) */
    uint8_t dv_st = sl_state.dv_status[sl_state.dv_unit];
    set_btn_style(ui.dv_btns[SL_IDX_0], (dv_st == 0x02) ? "cc-ctrl" : NULL);   /* West */
    set_btn_style(ui.dv_btns[SL_IDX_1], (dv_st == 0x01) ? "cc-ctrl" : NULL);   /* East */
    set_btn_style(ui.dv_btns[SL_IDX_2], (dv_st == 0x03) ? "cc-ctrl" : NULL);   /* Broadside */
    set_btn_style(ui.dv_btns[SL_IDX_3], (dv_st == 0x00) ? "cc-orange" : NULL); /* Off */
    /* Shared Apex Loop */
    uint8_t sal_hdg = sl_state.sal_heading[sl_state.sal_unit];
    uint8_t sal_md  = sl_state.sal_mode[sl_state.sal_unit];
    for (int i = 0; i < SL_SAL_DIRS; i++) {
      set_btn_style(ui.sal_dir_btns[i], (sal_hdg == (uint8_t)i) ? "cc-radio-active" : NULL);
    }
    set_btn_style(ui.sal_mode_btns[SL_IDX_0], (sal_md == 1) ? "cc-ctrl" : NULL);
    set_btn_style(ui.sal_mode_btns[SL_IDX_1], (sal_md == 2) ? "cc-ctrl" : NULL);
    /* Status Label */
    if (ui.lbl_status) {
      char st[SL_PKT_LEN];
      const char *bname = (rs->band >= 1 && rs->band <= SL_MAX_BANDS) ? SL_BAND_NAMES[rs->band] : "None";
      snprintf(st, sizeof(st), "BM-5 #%u | R%d | Band: %s | Freq: %u kHz | Relays: 0x%04X | FW: %s",
	       sl_state.bm5_unit, r, bname, rs->freq_khz, sl_state.relay_mask,
	       sl_state.fw_version[SL_IDX_0] ? sl_state.fw_version : "N/A");
      gtk_label_set_text(GTK_LABEL(ui.lbl_status), st);
    }
}
/* =========================================================================
   • Protocol Callbacks -> GTK4 UI Updates
   • ========================================================================= */
static void cb_state_changed(void *user_data) {
  (void)user_data;
  refresh_ui();
}
static void cb_link_changed(SlLinkStatus status, void *user_data) {
  (void)user_data;
  if (!ui.lbl_link || !ui.btn_connect) return;
  switch (status) {
  case SL_LINK_DISCONNECTED:
    gtk_button_set_label(GTK_BUTTON(ui.btn_connect), "Connect");
    gtk_label_set_text(GTK_LABEL(ui.lbl_link), "DISCONNECTED");
    gtk_widget_remove_css_class(ui.lbl_link, "status-ok");
    break;
  case SL_LINK_CONNECTING:
    gtk_button_set_label(GTK_BUTTON(ui.btn_connect), "Disconnect");
    gtk_label_set_text(GTK_LABEL(ui.lbl_link), "CONNECTING...");
    gtk_widget_remove_css_class(ui.lbl_link, "status-ok");
    break;
  case SL_LINK_OK:
    gtk_label_set_text(GTK_LABEL(ui.lbl_link), "LINK OK");
    gtk_widget_add_css_class(ui.lbl_link, "status-ok");
    break;
  case SL_LINK_TIMEOUT:
    gtk_label_set_text(GTK_LABEL(ui.lbl_link), "LINK TIMEOUT");
    gtk_widget_remove_css_class(ui.lbl_link, "status-ok");
    break;
  }
}
static void cb_log(const char *msg, void *user_data) {
  (void)user_data;
  log_msg("%s", msg);
}
static void cb_packet(uint8_t src, uint8_t cmd, const uint8_t *payload, size_t len, void *user_data) {
  (void)user_data;
  dialogs_on_packet(src, cmd, payload, len);
}
/* =========================================================================
   • Serial Port Discovery & GIOChannel Watch
   • ========================================================================= */
static void refresh_port_dropdown(void) {
  size_t slen = strlen(ui.saved_port);
  while (slen > 0 && (ui.saved_port[slen - 1] == '\n' ||
		      ui.saved_port[slen - 1] == '\r' ||
		      ui.saved_port[slen - 1] == ' ')) {
    ui.saved_port[--slen] = '\0';
  }
  char entries[SL_DATA_LEN][SL_PORT_LEN];
  size_t sel_idx = 0;
  size_t count = sl_enumerate_ports(entries, SL_DATA_LEN, ui.saved_port, &sel_idx);
  const char *ptrs[SL_DATA_LEN + 1];
  for (size_t i = 0; i < count; i++) {
    ptrs[i] = entries[i];
  }
  ptrs[count] = NULL;
  guint old_n = g_list_model_get_n_items(G_LIST_MODEL(ui.port_model));
  gtk_string_list_splice(ui.port_model, 0, old_n, ptrs);
  if (ui.port_dropdown && count > 0) {
    gtk_drop_down_set_selected(GTK_DROP_DOWN(ui.port_dropdown), (guint)sel_idx);
  }
}
static gboolean on_serial_io(GIOChannel *source, GIOCondition cond, gpointer data) {
  (void)source;
  (void)data;
  if (cond & (G_IO_HUP | G_IO_ERR)) {
    log_msg("Serial port disconnected.");
    ui.io_watch_id = 0;
    sl_disconnect();
    return FALSE;
  }
  uint8_t buf[SL_PKT_LEN];
  ssize_t n = read(sl_state.fd, buf, sizeof(buf));
  if (n > 0) {
    sl_feed_rx(buf, (size_t)n);
  }
  return TRUE;
}

static gboolean on_tick_timer(gpointer data) {
  (void)data;
  sl_tick(100);
  return TRUE;
}

/* =========================================================================
   • Main Window Callbacks
   • ========================================================================= */

static void on_connect_clicked(GtkButton *btn, gpointer data) {
  (void)btn; (void)data;
  if (sl_state.fd >= 0) {
    if (ui.io_watch_id > 0) {
      g_source_remove(ui.io_watch_id);
      ui.io_watch_id = 0;
    }
    sl_disconnect();
    log_msg("Serial port closed.");
    return;
  }
  guint sel_idx = gtk_drop_down_get_selected(GTK_DROP_DOWN(ui.port_dropdown));
  const char *label = (sel_idx != GTK_INVALID_LIST_POSITION)
    ? gtk_string_list_get_string(ui.port_model, sel_idx)
    : NULL;
  if (!label) label = "/dev/ttyUSB0";
  int fd = sl_connect(label, sl_state.legacy_baud);
  if (fd < 0) {
    log_msg("Failed to open %s: %s", label, strerror(errno));
    return;
  }
  snprintf(ui.saved_port, sizeof(ui.saved_port), "%s", label);
  save_ini_settings();
  GIOChannel *ch = g_io_channel_unix_new(fd);
  g_io_channel_set_encoding(ch, NULL, NULL);
  ui.io_watch_id = g_io_add_watch(ch, G_IO_IN | G_IO_HUP | G_IO_ERR, on_serial_io, NULL);
  g_io_channel_unref(ch);
  log_msg("Opened %s at %s bps", ui.saved_port, sl_state.legacy_baud ? "9600" : "57600");
}

static void on_refresh_ports_clicked(GtkButton *btn, gpointer data) {
  (void)btn; (void)data;
  refresh_port_dropdown();
  log_msg("Serial port list refreshed.");
}

static void on_legacy_clicked(GtkButton *btn, gpointer data) {
  (void)btn; (void)data;
  bool next_legacy = !sl_state.legacy_baud;
  sl_set_baud(next_legacy);
  gtk_button_set_label(GTK_BUTTON(ui.btn_legacy), next_legacy ? "9600 bps" : "57600 bps");
  set_btn_style(ui.btn_legacy, next_legacy ? "cc-orange" : NULL);
  if (sl_state.fd >= 0) {
    log_msg("Changed active baud rate to %s bps", next_legacy ? "9600" : "57600");
  }
  save_ini_settings();
}

static void on_unit_changed(GObject *obj, GParamSpec *pspec, gpointer data) {
  (void)pspec;
  int which = GPOINTER_TO_INT(data);
  uint8_t val = (uint8_t)(gtk_drop_down_get_selected(GTK_DROP_DOWN(obj)) + 1);
  switch (which) {
  case 0:
    sl_state.bm5_unit = val;
    sl_query_bm5_info();
    break;
  case 1: sl_state.pb2_unit = val; break;
  case 2: sl_state.pb3_unit = val; break;
  case 3: sl_state.sq4_unit = val; break;
  case 4: sl_state.sal_unit = val; break;
  case 5: sl_state.dv_unit  = val; break;
  default: break;
  }
  save_ini_settings();
  refresh_ui();
}
static void on_panel_toggled(GtkCheckButton *cb, gpointer data) {
  int which = GPOINTER_TO_INT(data);
  bool active = gtk_check_button_get_active(cb);
  switch (which) {
  case 0: ui.show_rx  = active; break;
  case 1: ui.show_pb2 = active; break;
  case 2: ui.show_pb3 = active; break;
  case 3: ui.show_sq4 = active; break;
  case 4: ui.show_sal = active; break;
  case 5: ui.show_dv  = active; break;
  default: break;
  }
  apply_panel_visibility();
  save_ini_settings();
}
static void on_radio_clicked(GtkButton *btn, gpointer data) {
  (void)btn;
  sl_state.current_radio = GPOINTER_TO_INT(data);
  refresh_ui();
}
static void on_auto_clicked(GtkButton *btn, gpointer data) {
  (void)btn; (void)data;
  int r = sl_state.current_radio;
  SlRadioState *rs = &sl_state.radios[r];
  rs->auto_mode = !rs->auto_mode;
  if (rs->auto_mode) {
    sl_set_auto_mode((uint8_t)r);
    if (rs->radio_band > 0) {
      rs->band = rs->radio_band;
      rs->ant_mask = rs->last_mask[rs->band];
    }
  }
  refresh_ui();
  sl_send_radio_state();
}
static void on_mode_clicked(GtkButton *btn, gpointer data) {
  (void)btn; (void)data;
  sl_state.macro_mode = !sl_state.macro_mode;
  if (!sl_state.macro_mode) {
    ui.multi_select = false;
  }
  save_ini_settings();
  refresh_ui();
}

static void on_multi_clicked(GtkButton *btn, gpointer data) {
  (void)btn; (void)data;
  if (!sl_state.macro_mode) return;
  ui.multi_select = !ui.multi_select;
  refresh_ui();
}

static void on_band_clicked(GtkButton *btn, gpointer data) {
  (void)btn;
  int b = GPOINTER_TO_INT(data);
  int r = sl_state.current_radio;
  SlRadioState *rs = &sl_state.radios[r];
  rs->auto_mode = false;
  rs->band = b;
  if (rs->last_mask[b] != 0) rs->ant_mask = rs->last_mask[b];
  refresh_ui();
  if (sl_state.macro_mode) {
    sl_send_radio_state();
  } else {
    sl_set_radio_band((uint8_t)r, (uint8_t)b);
    sl_send_macro_name((uint8_t)r);
  }
}

static void on_ant_clicked(GtkButton *btn, gpointer data) {

  (void)btn;
  int idx = GPOINTER_TO_INT(data);
  uint16_t bit = (uint16_t)(1U << idx);
  SlRadioState *rs = &sl_state.radios[sl_state.current_radio];
  rs->auto_mode = false;
  if (sl_state.macro_mode && ui.multi_select) {
    if ((rs->ant_mask & bit) && __builtin_popcount(rs->ant_mask) > 1) {
      rs->ant_mask ^= bit;
    } else {
      rs->ant_mask |= bit;
    }
  } else {
    rs->ant_mask = bit;
  }
  if (rs->band >= 1 && rs->band <= SL_MAX_BANDS) {
    rs->last_mask[rs->band] = rs->ant_mask;
  }
  refresh_ui();
  sl_send_radio_state();
  sl_send_macro_name((uint8_t)sl_state.current_radio);
}

static void on_rx_ant_clicked(GtkButton *btn, gpointer data) {
  (void)btn;
  int idx = GPOINTER_TO_INT(data);
  sl_state.radios[sl_state.current_radio].rx_mask = (uint16_t)(1U << idx);
  refresh_ui();
  sl_send_radio_state();
}
static void on_pb2_clicked(GtkButton *btn, gpointer data) {
  (void)btn;
  uint8_t cmd_byte = (uint8_t)GPOINTER_TO_INT(data);
  uint8_t st = sl_state.pb2_status[sl_state.pb2_unit];
  if (cmd_byte == 0x32) cmd_byte = (st & SL_SM_PHASE) ? 0x32 : 0x33;
  if (cmd_byte == 0x30) cmd_byte = (st & SL_SM_AUX) ? 0x30 : 0x31;
  sl_set_stack_match2(cmd_byte);
}
static void on_pb3_clicked(GtkButton *btn, gpointer data) {
  (void)btn;
  uint8_t cmd_byte = (uint8_t)GPOINTER_TO_INT(data);
  uint8_t st = sl_state.pb3_status[sl_state.pb3_unit];
  if (cmd_byte == 0x30) cmd_byte = (st & SL_SM_AUX) ? 0x30 : 0x31;
  sl_set_stack_match3(cmd_byte);
}
static void on_sq4_clicked(GtkButton *btn, gpointer data) {
  (void)btn;
  sl_set_four_square((uint8_t)GPOINTER_TO_INT(data));
}
static void on_dv_clicked(GtkButton *btn, gpointer data) {
  (void)btn;
  sl_set_dual_verticals((uint8_t)GPOINTER_TO_INT(data));
}
static void on_sal_clicked(GtkButton *btn, gpointer data) {
  (void)btn;
  sl_set_shared_apex((uint8_t)GPOINTER_TO_INT(data));
}
static void on_open_band_table(GtkButton *btn, gpointer data) {
  (void)btn; (void)data;
  show_band_table_dialog(GTK_WINDOW(ui.window));
}
static void on_open_relays(GtkButton *btn, gpointer data) {
  (void)btn; (void)data;
  show_relay_matrix_dialog(GTK_WINDOW(ui.window));
}
static void on_open_segments(GtkButton *btn, gpointer data) {
  (void)btn; (void)data;
  show_segments_dialog(GTK_WINDOW(ui.window));
}
static GtkWidget *make_cc_button(const char *label, GCallback cb, gpointer data) {
  GtkWidget *btn = gtk_button_new_with_label(label);
  gtk_widget_add_css_class(btn, "cc-btn");
  if (cb) g_signal_connect(btn, "clicked", cb, data);
  return btn;
}
static GtkWidget *make_unit_dropdown(uint8_t initial_unit, int which_id) {
  const char * const units[] = { "#1", "#2", "#3", "#4", "#5", "#6", NULL };
  GtkWidget *dd = gtk_drop_down_new_from_strings(units);
  guint idx = (initial_unit >= 1 && initial_unit <= SL_MAX_UNITS) ? (guint)(initial_unit - 1) : 0;
  gtk_drop_down_set_selected(GTK_DROP_DOWN(dd), idx);
  g_signal_connect(dd, "notify::selected", G_CALLBACK(on_unit_changed), GINT_TO_POINTER(which_id));
  return dd;
}
static GtkWidget *make_unit_frame(const char *title, uint8_t initial_unit, int which_id) {
  GtkWidget *frame = gtk_frame_new(NULL);
  GtkWidget *hdr = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
  gtk_box_append(GTK_BOX(hdr), gtk_label_new(title));
  gtk_box_append(GTK_BOX(hdr), make_unit_dropdown(initial_unit, which_id));
  gtk_frame_set_label_widget(GTK_FRAME(frame), hdr);
  return frame;
}
static GtkWidget *build_panels_popover_button(void) {
  GtkWidget *menu_btn = gtk_menu_button_new();
  gtk_menu_button_set_label(GTK_MENU_BUTTON(menu_btn), "Panels");
  gtk_widget_add_css_class(menu_btn, "cc-btn");
  GtkWidget *pop = gtk_popover_new();
  GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6);
  gtk_widget_set_margin_start(box, 10);
  gtk_widget_set_margin_end(box, 10);
  gtk_widget_set_margin_top(box, 10);
  gtk_widget_set_margin_bottom(box, 10);
  const struct {
    const char *label;
    bool initial;
    int id;
  } items[] = {
    { "RX Antennas",        ui.show_rx,  0 },
    { "StackMatch II",      ui.show_pb2, 1 },
    { "StackMatch III",     ui.show_pb3, 2 },
    { "Four Square",        ui.show_sq4, 3 },
    { "Shared Apex Loop",   ui.show_sal, 4 },
    { "Dual Verticals",     ui.show_dv,  5 }
  };
  for (size_t i = 0; i < G_N_ELEMENTS(items); i++) {
    GtkWidget *cb = gtk_check_button_new_with_label(items[i].label);
    gtk_check_button_set_active(GTK_CHECK_BUTTON(cb), items[i].initial);
    g_signal_connect(cb, "toggled", G_CALLBACK(on_panel_toggled), GINT_TO_POINTER(items[i].id));
    gtk_box_append(GTK_BOX(box), cb);
  }
  gtk_popover_set_child(GTK_POPOVER(pop), box);
  gtk_menu_button_set_popover(GTK_MENU_BUTTON(menu_btn), pop);
  return menu_btn;
}

static void on_autoconnect_toggled(GtkCheckButton *cb, gpointer data) {
    (void)data;
    ui.auto_connect = gtk_check_button_get_active(cb);
    save_ini_settings();
}

static void activate(GtkApplication *gtk_app, gpointer data) {
  (void)data;
  GtkCssProvider *provider = gtk_css_provider_new();
  gtk_css_provider_load_from_string(provider, APP_CSS);
  gtk_style_context_add_provider_for_display(
					     gdk_display_get_default(), GTK_STYLE_PROVIDER(provider),
					     GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
  g_object_unref(provider);
  ui.window = gtk_application_window_new(gtk_app);
  gtk_window_set_title(GTK_WINDOW(ui.window), "ShackLAN ControlCenter (Linux GTK4)");
  gtk_window_set_default_size(GTK_WINDOW(ui.window), 1380, 760);
  GtkWidget *root = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
  gtk_widget_set_margin_start(root, 10);
  gtk_widget_set_margin_end(root, 10);
  gtk_widget_set_margin_top(root, 10);
  gtk_widget_set_margin_bottom(root, 10);
  gtk_window_set_child(GTK_WINDOW(ui.window), root);
  /* --- Top Communications & Configuration Toolbar --- */
  GtkWidget *top_bar = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
  gtk_box_append(GTK_BOX(root), top_bar);
  ui.port_model = gtk_string_list_new(NULL);
  ui.port_dropdown = gtk_drop_down_new(G_LIST_MODEL(ui.port_model), NULL);
  refresh_port_dropdown();
  gtk_box_append(GTK_BOX(top_bar), ui.port_dropdown);
  gtk_box_append(GTK_BOX(top_bar), make_cc_button("Refresh", G_CALLBACK(on_refresh_ports_clicked), NULL));
  ui.btn_connect = make_cc_button("Connect", G_CALLBACK(on_connect_clicked), NULL);
  gtk_box_append(GTK_BOX(top_bar), ui.btn_connect);

  ui.btn_legacy = make_cc_button(sl_state.legacy_baud ? "9600 bps" : "57600 bps",
				 G_CALLBACK(on_legacy_clicked), NULL);
  if (sl_state.legacy_baud) set_btn_style(ui.btn_legacy, "cc-orange");
  gtk_box_append(GTK_BOX(top_bar), ui.btn_legacy);
  
  ui.chk_autoconnect = gtk_check_button_new_with_label("Auto-Connect");
  gtk_check_button_set_active(GTK_CHECK_BUTTON(ui.chk_autoconnect), ui.auto_connect);
  g_signal_connect(ui.chk_autoconnect, "toggled", G_CALLBACK(on_autoconnect_toggled), NULL);
  gtk_box_append(GTK_BOX(top_bar), ui.chk_autoconnect);

  ui.lbl_link = gtk_label_new("DISCONNECTED");
  gtk_widget_add_css_class(ui.lbl_link, "status-pill");
  gtk_box_append(GTK_BOX(top_bar), ui.lbl_link);
  GtkWidget *spacer = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
  gtk_widget_set_hexpand(spacer, TRUE);
  gtk_box_append(GTK_BOX(top_bar), spacer);
  gtk_box_append(GTK_BOX(top_bar), gtk_label_new("BM-5:"));
  gtk_box_append(GTK_BOX(top_bar), make_unit_dropdown(sl_state.bm5_unit, 0));
  gtk_box_append(GTK_BOX(top_bar), make_cc_button("Band Table", G_CALLBACK(on_open_band_table), NULL));
  gtk_box_append(GTK_BOX(top_bar), make_cc_button("Relay Matrix", G_CALLBACK(on_open_relays), NULL));
  gtk_box_append(GTK_BOX(top_bar), make_cc_button("Freq Segments", G_CALLBACK(on_open_segments), NULL));
  gtk_box_append(GTK_BOX(top_bar), build_panels_popover_button());
  ui.btn_mode = make_cc_button("Mode: Direct", G_CALLBACK(on_mode_clicked), NULL);
  gtk_box_append(GTK_BOX(top_bar), ui.btn_mode);
  ui.btn_multi = make_cc_button("Multi-Select", G_CALLBACK(on_multi_clicked), NULL);
  gtk_box_append(GTK_BOX(top_bar), ui.btn_multi);
  /* --- Radio & Band Matrix --- */
  GtkWidget *band_frame = gtk_frame_new("Radios & Bands");
  gtk_box_append(GTK_BOX(root), band_frame);
  GtkWidget *band_vbox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6);
  gtk_widget_set_margin_start(band_vbox, 8);
  gtk_widget_set_margin_end(band_vbox, 8);
  gtk_widget_set_margin_top(band_vbox, 6);
  gtk_widget_set_margin_bottom(band_vbox, 8);
  gtk_frame_set_child(GTK_FRAME(band_frame), band_vbox);
  GtkWidget *radio_row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
  gtk_box_append(GTK_BOX(band_vbox), radio_row);
  for (int r = 1; r <= SL_MAX_RADIOS; r++) {
    char lbl[SL_STR_LEN];
    snprintf(lbl, sizeof(lbl), "Radio %d", r);
    ui.radio_btns[r] = make_cc_button(lbl, G_CALLBACK(on_radio_clicked), GINT_TO_POINTER(r));
    gtk_widget_set_hexpand(ui.radio_btns[r], TRUE);
    gtk_box_append(GTK_BOX(radio_row), ui.radio_btns[r]);
  }
  ui.btn_auto = make_cc_button("AUTO", G_CALLBACK(on_auto_clicked), NULL);
  gtk_widget_set_hexpand(ui.btn_auto, TRUE);
  gtk_box_append(GTK_BOX(radio_row), ui.btn_auto);
  GtkWidget *band_row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 4);
  gtk_box_append(GTK_BOX(band_vbox), band_row);
  for (int b = 1; b <= SL_MAX_BANDS; b++) {
    ui.band_btns[b] = make_cc_button(SL_BAND_NAMES[b], G_CALLBACK(on_band_clicked), GINT_TO_POINTER(b));
    gtk_widget_set_hexpand(ui.band_btns[b], TRUE);
    gtk_box_append(GTK_BOX(band_row), ui.band_btns[b]);
  }
  /* --- Middle Equipment Control Row --- */
  GtkWidget *mid_box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
  gtk_box_append(GTK_BOX(root), mid_box);
  /* 0: Main 12-Slot Antennas / Macros */
  GtkWidget *ant_frame = gtk_frame_new("Main Antennas / Macros (Slots 1-12)");
  gtk_widget_set_hexpand(ant_frame, TRUE);
  gtk_box_append(GTK_BOX(mid_box), ant_frame);
  GtkWidget *ant_grid = gtk_grid_new();
  gtk_grid_set_column_spacing(GTK_GRID(ant_grid), 5);
  gtk_grid_set_row_spacing(GTK_GRID(ant_grid), 5);
  gtk_widget_set_margin_start(ant_grid, 8);
  gtk_widget_set_margin_end(ant_grid, 8);
  gtk_widget_set_margin_top(ant_grid, 6);
  gtk_widget_set_margin_bottom(ant_grid, 8);
  gtk_frame_set_child(GTK_FRAME(ant_frame), ant_grid);
  for (int i = 0; i < SL_MAX_ANTENNAS; i++) {
    ui.ant_btns[i] = make_cc_button(sl_state.ant_labels[i], G_CALLBACK(on_ant_clicked), GINT_TO_POINTER(i));
    gtk_widget_set_hexpand(ui.ant_btns[i], TRUE);
    gtk_grid_attach(GTK_GRID(ant_grid), ui.ant_btns[i], i % 3, i / 3, 1, 1);
  }
  /* 1: RX 12-Slot Antennas */
  ui.rx_frame = gtk_frame_new("RX Antennas (Slots 1-12)");
  gtk_widget_set_hexpand(ui.rx_frame, TRUE);
  gtk_box_append(GTK_BOX(mid_box), ui.rx_frame);
  GtkWidget *rx_grid = gtk_grid_new();
  gtk_grid_set_column_spacing(GTK_GRID(rx_grid), 5);
  gtk_grid_set_row_spacing(GTK_GRID(rx_grid), 5);
  gtk_widget_set_margin_start(rx_grid, 8);
  gtk_widget_set_margin_end(rx_grid, 8);
  gtk_widget_set_margin_top(rx_grid, 6);
  gtk_widget_set_margin_bottom(rx_grid, 8);
  gtk_frame_set_child(GTK_FRAME(ui.rx_frame), rx_grid);
  for (int i = 0; i < SL_MAX_ANTENNAS; i++) {
    ui.rx_btns[i] = make_cc_button(sl_state.ant_labels[i], G_CALLBACK(on_rx_ant_clicked), GINT_TO_POINTER(i));
    gtk_widget_set_hexpand(ui.rx_btns[i], TRUE);
    gtk_grid_attach(GTK_GRID(rx_grid), ui.rx_btns[i], i % 3, i / 3, 1, 1);
  }
  /* 2: StackMatch II (PB-2) */
  ui.pb2_frame = make_unit_frame("StackMatch II", sl_state.pb2_unit, 1);
  gtk_box_append(GTK_BOX(mid_box), ui.pb2_frame);
  GtkWidget *pb2_vbox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 5);
  gtk_widget_set_margin_start(pb2_vbox, 8);
  gtk_widget_set_margin_end(pb2_vbox, 8);
  gtk_widget_set_margin_top(pb2_vbox, 6);
  gtk_widget_set_margin_bottom(pb2_vbox, 8);
  gtk_frame_set_child(GTK_FRAME(ui.pb2_frame), pb2_vbox);
  ui.pb2_btns[SL_IDX_0] = make_cc_button("Top", G_CALLBACK(on_pb2_clicked), GINT_TO_POINTER(SL_SM_TOP));
  ui.pb2_btns[SL_IDX_1] = make_cc_button("Bottom", G_CALLBACK(on_pb2_clicked), GINT_TO_POINTER(SL_SM_BOT));
  ui.pb2_btns[SL_IDX_2] = make_cc_button("All", G_CALLBACK(on_pb2_clicked), GINT_TO_POINTER(SL_SM_ALL));
  ui.pb2_btns[SL_IDX_3] = make_cc_button("Phase", G_CALLBACK(on_pb2_clicked), GINT_TO_POINTER(0x32));
  ui.pb2_btns[SL_IDX_4] = make_cc_button("Aux", G_CALLBACK(on_pb2_clicked), GINT_TO_POINTER(0x30));
  for (int i = 0; i < SL_PB2_COUNT; i++) gtk_box_append(GTK_BOX(pb2_vbox), ui.pb2_btns[i]);
  /* 3: StackMatch III (PB-3) */
  ui.pb3_frame = make_unit_frame("StackMatch III", sl_state.pb3_unit, 2);
  gtk_box_append(GTK_BOX(mid_box), ui.pb3_frame);
  GtkWidget *pb3_grid = gtk_grid_new();
  gtk_grid_set_column_spacing(GTK_GRID(pb3_grid), 5);
  gtk_grid_set_row_spacing(GTK_GRID(pb3_grid), 5);
  gtk_widget_set_margin_start(pb3_grid, 8);
  gtk_widget_set_margin_end(pb3_grid, 8);
  gtk_widget_set_margin_top(pb3_grid, 6);
  gtk_widget_set_margin_bottom(pb3_grid, 8);
  gtk_frame_set_child(GTK_FRAME(ui.pb3_frame), pb3_grid);
  ui.pb3_btns[SL_IDX_0] = make_cc_button("Top", G_CALLBACK(on_pb3_clicked), GINT_TO_POINTER(SL_SM_TOP));
  ui.pb3_btns[SL_IDX_1] = make_cc_button("Mid", G_CALLBACK(on_pb3_clicked), GINT_TO_POINTER(SL_SM_MID));
  ui.pb3_btns[SL_IDX_2] = make_cc_button("Bot", G_CALLBACK(on_pb3_clicked), GINT_TO_POINTER(SL_SM_BOT));
  ui.pb3_btns[SL_IDX_3] = make_cc_button("Top+Mid", G_CALLBACK(on_pb3_clicked), GINT_TO_POINTER(SL_SM_TOPMID));
  ui.pb3_btns[SL_IDX_4] = make_cc_button("Top+Bot", G_CALLBACK(on_pb3_clicked), GINT_TO_POINTER(SL_SM_TOPBOT));
  ui.pb3_btns[SL_IDX_5] = make_cc_button("Mid+Bot", G_CALLBACK(on_pb3_clicked), GINT_TO_POINTER(SL_SM_MIDBOT));
  ui.pb3_btns[SL_IDX_6] = make_cc_button("All (3)", G_CALLBACK(on_pb3_clicked), GINT_TO_POINTER(SL_SM_ALL_3));
  ui.pb3_btns[SL_IDX_7] = make_cc_button("Aux", G_CALLBACK(on_pb3_clicked), GINT_TO_POINTER(0x30));
  gtk_grid_attach(GTK_GRID(pb3_grid), ui.pb3_btns[SL_IDX_0], 0, 0, 1, 1);
  gtk_grid_attach(GTK_GRID(pb3_grid), ui.pb3_btns[SL_IDX_3], 1, 0, 1, 1);
  gtk_grid_attach(GTK_GRID(pb3_grid), ui.pb3_btns[SL_IDX_1], 0, 1, 1, 1);
  gtk_grid_attach(GTK_GRID(pb3_grid), ui.pb3_btns[SL_IDX_4], 1, 1, 1, 1);
  gtk_grid_attach(GTK_GRID(pb3_grid), ui.pb3_btns[SL_IDX_2], 0, 2, 1, 1);
  gtk_grid_attach(GTK_GRID(pb3_grid), ui.pb3_btns[SL_IDX_5], 1, 2, 1, 1);
  gtk_grid_attach(GTK_GRID(pb3_grid), ui.pb3_btns[SL_IDX_6], 0, 3, 1, 1);
  gtk_grid_attach(GTK_GRID(pb3_grid), ui.pb3_btns[SL_IDX_7], 1, 3, 1, 1);
  /* 4: 4-Square */
  ui.sq4_frame = make_unit_frame("Four Square", sl_state.sq4_unit, 3);
  gtk_box_append(GTK_BOX(mid_box), ui.sq4_frame);
  GtkWidget *sq4_grid = gtk_grid_new();
  gtk_grid_set_column_spacing(GTK_GRID(sq4_grid), 5);
  gtk_grid_set_row_spacing(GTK_GRID(sq4_grid), 5);
  gtk_widget_set_margin_start(sq4_grid, 8);
  gtk_widget_set_margin_end(sq4_grid, 8);
  gtk_widget_set_margin_top(sq4_grid, 6);
  gtk_widget_set_margin_bottom(sq4_grid, 8);
  gtk_frame_set_child(GTK_FRAME(ui.sq4_frame), sq4_grid);
  ui.sq4_btns[SL_IDX_0] = make_cc_button("NW", G_CALLBACK(on_sq4_clicked), GINT_TO_POINTER(0x02));
  ui.sq4_btns[SL_IDX_1] = make_cc_button("NE", G_CALLBACK(on_sq4_clicked), GINT_TO_POINTER(0x03));
  ui.sq4_btns[SL_IDX_2] = make_cc_button("SW", G_CALLBACK(on_sq4_clicked), GINT_TO_POINTER(0x01));
  ui.sq4_btns[SL_IDX_3] = make_cc_button("SE", G_CALLBACK(on_sq4_clicked), GINT_TO_POINTER(0x04));
  ui.sq4_btns[SL_IDX_4] = make_cc_button("Omni", G_CALLBACK(on_sq4_clicked), GINT_TO_POINTER(0x05));
  gtk_grid_attach(GTK_GRID(sq4_grid), ui.sq4_btns[SL_IDX_0], 0, 0, 1, 1);
  gtk_grid_attach(GTK_GRID(sq4_grid), ui.sq4_btns[SL_IDX_1], 1, 0, 1, 1);
  gtk_grid_attach(GTK_GRID(sq4_grid), ui.sq4_btns[SL_IDX_2], 0, 1, 1, 1);
  gtk_grid_attach(GTK_GRID(sq4_grid), ui.sq4_btns[SL_IDX_3], 1, 1, 1, 1);
  gtk_grid_attach(GTK_GRID(sq4_grid), ui.sq4_btns[SL_IDX_4], 0, 2, 2, 1);
  /* 5: Shared Apex Loop */
  ui.sal_frame = make_unit_frame("Shared Apex", sl_state.sal_unit, 4);
  gtk_box_append(GTK_BOX(mid_box), ui.sal_frame);
  GtkWidget *sal_grid = gtk_grid_new();
  gtk_grid_set_column_spacing(GTK_GRID(sal_grid), 4);
  gtk_grid_set_row_spacing(GTK_GRID(sal_grid), 4);
  gtk_widget_set_margin_start(sal_grid, 8);
  gtk_widget_set_margin_end(sal_grid, 8);
  gtk_widget_set_margin_top(sal_grid, 6);
  gtk_widget_set_margin_bottom(sal_grid, 8);
  gtk_frame_set_child(GTK_FRAME(ui.sal_frame), sal_grid);
  const char *sal_lbls[SL_SAL_DIRS]   = { "NE", "E", "SE", "S", "SW", "W", "NW", "N" };
  const uint8_t sal_cmds[SL_SAL_DIRS] = { 0x11, 0x12, 0x13, 0x14, 0x15, 0x16, 0x17, 0x10 };
  const int sal_pos[SL_SAL_DIRS][SL_TWO] = { {2,0}, {2,1}, {2,2}, {1,2}, {0,2}, {0,1}, {0,0}, {1,0} };
  for (int i = 0; i < SL_SAL_DIRS; i++) {
    ui.sal_dir_btns[i] = make_cc_button(sal_lbls[i], G_CALLBACK(on_sal_clicked), GINT_TO_POINTER(sal_cmds[i]));
    gtk_grid_attach(GTK_GRID(sal_grid), ui.sal_dir_btns[i], sal_pos[i][SL_IDX_0], sal_pos[i][SL_IDX_1], 1, 1);
  }
  ui.sal_mode_btns[SL_IDX_0] = make_cc_button("Uni", G_CALLBACK(on_sal_clicked), GINT_TO_POINTER(0x03));
  ui.sal_mode_btns[SL_IDX_1] = make_cc_button("Bi", G_CALLBACK(on_sal_clicked), GINT_TO_POINTER(0x04));
  ui.sal_mode_btns[SL_IDX_2] = make_cc_button("Flip", G_CALLBACK(on_sal_clicked), GINT_TO_POINTER(0x05));
  gtk_grid_attach(GTK_GRID(sal_grid), ui.sal_mode_btns[SL_IDX_0], 0, 3, 1, 1);
  gtk_grid_attach(GTK_GRID(sal_grid), ui.sal_mode_btns[SL_IDX_1], 1, 3, 1, 1);
  gtk_grid_attach(GTK_GRID(sal_grid), ui.sal_mode_btns[SL_IDX_2], 2, 3, 1, 1);
  /* 6: Dual Verticals ($80, Cmd $48: 0=None, 1=East, 2=West, 3=Broadside) */
  ui.dv_frame = make_unit_frame("Dual Verticals", sl_state.dv_unit, 5);
  gtk_box_append(GTK_BOX(mid_box), ui.dv_frame);
  GtkWidget *dv_vbox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 5);
  gtk_widget_set_margin_start(dv_vbox, 8);
  gtk_widget_set_margin_end(dv_vbox, 8);
  gtk_widget_set_margin_top(dv_vbox, 6);
  gtk_widget_set_margin_bottom(dv_vbox, 8);
  gtk_frame_set_child(GTK_FRAME(ui.dv_frame), dv_vbox);
  ui.dv_btns[SL_IDX_0] = make_cc_button("West", G_CALLBACK(on_dv_clicked), GINT_TO_POINTER(0x02));
  ui.dv_btns[SL_IDX_1] = make_cc_button("East", G_CALLBACK(on_dv_clicked), GINT_TO_POINTER(0x01));
  ui.dv_btns[SL_IDX_2] = make_cc_button("Broadside", G_CALLBACK(on_dv_clicked), GINT_TO_POINTER(0x03));
  ui.dv_btns[SL_IDX_3] = make_cc_button("Off", G_CALLBACK(on_dv_clicked), GINT_TO_POINTER(0x00));
  for (int i = 0; i < SL_DV_COUNT; i++) gtk_box_append(GTK_BOX(dv_vbox), ui.dv_btns[i]);
  /* --- 16-LED Relay / Active Output Monitor --- */
  GtkWidget *led_frame = gtk_frame_new("Active Relays / Output Monitor (RC-16 / BM-5)");
  gtk_box_append(GTK_BOX(root), led_frame);
  GtkWidget *led_box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 4);
  gtk_widget_set_margin_start(led_box, 8);
  gtk_widget_set_margin_end(led_box, 8);
  gtk_widget_set_margin_top(led_box, 6);
  gtk_widget_set_margin_bottom(led_box, 6);
  gtk_frame_set_child(GTK_FRAME(led_frame), led_box);
  for (int i = 0; i < SL_MAX_RELAYS; i++) {
    char num[SL_STR_LEN];
    snprintf(num, sizeof(num), "%d", i + 1);
    ui.relay_leds[i] = gtk_label_new(num);
    gtk_widget_set_hexpand(ui.relay_leds[i], TRUE);
    gtk_widget_set_size_request(ui.relay_leds[i], -1, 24);
    gtk_widget_add_css_class(ui.relay_leds[i], "led-off");
    gtk_box_append(GTK_BOX(led_box), ui.relay_leds[i]);
  }
  /* --- Status Bar & Bus Monitor Log --- */
  ui.lbl_status = gtk_label_new("Ready");
  gtk_label_set_xalign(GTK_LABEL(ui.lbl_status), 0.0f);
  gtk_box_append(GTK_BOX(root), ui.lbl_status);
  GtkWidget *log_frame = gtk_frame_new("ShackLAN Bus Monitor");
  gtk_widget_set_vexpand(log_frame, TRUE);
  gtk_box_append(GTK_BOX(root), log_frame);
  GtkWidget *scroll = gtk_scrolled_window_new();
  gtk_widget_set_margin_start(scroll, 6);
  gtk_widget_set_margin_end(scroll, 6);
  gtk_widget_set_margin_top(scroll, 4);
  gtk_widget_set_margin_bottom(scroll, 6);
  gtk_frame_set_child(GTK_FRAME(log_frame), scroll);
  ui.log_view = gtk_text_view_new();
  gtk_text_view_set_editable(GTK_TEXT_VIEW(ui.log_view), FALSE);
  gtk_text_view_set_cursor_visible(GTK_TEXT_VIEW(ui.log_view), FALSE);
  ui.log_buf = gtk_text_view_get_buffer(GTK_TEXT_VIEW(ui.log_view));
  gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(scroll), ui.log_view);
  g_timeout_add(100, on_tick_timer, NULL);
  apply_panel_visibility();
  refresh_ui();
  log_msg("Ready. Settings stored in ~/.config/shacklan_cc/shacklan_cc.ini");
  gtk_window_present(GTK_WINDOW(ui.window));
  if (ui.auto_connect && ui.saved_port[SL_IDX_0] != '\0') {
    on_connect_clicked(NULL, NULL);
  }

}

int main(int argc, char **argv) {
  memset(&ui, 0, sizeof(ui));
  SlCallbacks cbs = {
    .on_state_changed = cb_state_changed,
    .on_link_changed  = cb_link_changed,
    .on_log           = cb_log,
    .on_packet        = cb_packet
  };
  sl_init(&cbs, NULL);
  load_ini_settings();
  GtkApplication *gtk_app = gtk_application_new("org.shacklan.controlcenter", G_APPLICATION_DEFAULT_FLAGS);
  g_signal_connect(gtk_app, "activate", G_CALLBACK(activate), NULL);
  int status = g_application_run(G_APPLICATION(gtk_app), argc, argv);
  if (ui.io_watch_id > 0) {
    g_source_remove(ui.io_watch_id);
    ui.io_watch_id = 0;
  }
  sl_disconnect();
  g_object_unref(gtk_app);
  return status;
}
