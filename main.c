#include "shacklan_cc.h"
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <errno.h>

AppState app;

static const char *APP_CSS =
    "window { background-color: #2b2b2b; color: #f2f2f2; }"
    "frame > label { color: #90d0ff; font-weight: bold; }"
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
    for (int i = 1; i <= MAX_RADIOS; i++) {
        if (i != radio && app.radios[i].band == band) return true;
    }
    return false;
}

void refresh_ui(void) {
    int r = app.current_radio;
    RadioState *rs = &app.radios[r];

    /* Radio selector buttons */
    for (int i = 1; i <= MAX_RADIOS; i++) {
        if (is_band_conflict(i, app.radios[i].band)) {
            set_btn_style(app.radio_btns[i], "cc-red");
        } else if (i == r) {
            set_btn_style(app.radio_btns[i], "cc-radio-active");
        } else {
            set_btn_style(app.radio_btns[i], NULL);
        }
    }

    /* Mode, Auto, Multi-Select */
    set_btn_style(app.btn_auto, rs->auto_mode ? "cc-green" : "cc-red");
    gtk_button_set_label(GTK_BUTTON(app.btn_mode), app.macro_mode ? "Mode: Macro" : "Mode: Direct");
    set_btn_style(app.btn_mode, app.macro_mode ? "cc-blue" : "cc-orange");
    set_btn_style(app.btn_multi, app.multi_select ? "cc-red" : NULL);

    /* Band buttons */
    for (int b = 1; b <= MAX_BANDS; b++) {
        if (rs->band == b) {
            if (is_band_conflict(r, b)) {
                set_btn_style(app.band_btns[b], "cc-red");
            } else {
                set_btn_style(app.band_btns[b], rs->auto_mode ? "cc-green" : "cc-blue");
            }
        } else {
            set_btn_style(app.band_btns[b], NULL);
        }
    }

    /* 12-Slot Main & RX Antenna Buttons */
    for (int a = 0; a < MAX_ANTENNAS; a++) {
        gtk_button_set_label(GTK_BUTTON(app.ant_btns[a]), app.ant_labels[a]);
        gtk_button_set_label(GTK_BUTTON(app.rx_btns[a]), app.ant_labels[a]);

        bool active = (rs->ant_mask & (1U << a)) != 0;
        set_btn_style(app.ant_btns[a], active ? "cc-orange" : NULL);

        bool rx_active = (rs->rx_mask & (1U << a)) != 0;
        set_btn_style(app.rx_btns[a], rx_active ? "cc-radio-active" : NULL);
    }

    /* 16-Relay LED Bar */
    for (int i = 0; i < MAX_RELAYS; i++) {
        bool on = (app.relay_mask & (1U << i)) != 0;
        gtk_widget_remove_css_class(app.relay_leds[i], on ? "led-off" : "led-on");
        gtk_widget_add_css_class(app.relay_leds[i], on ? "led-on" : "led-off");
    }

    /* StackMatch II (Per-Unit) */
    uint8_t pb2_st = app.pb2_status[app.pb2_unit];
    set_btn_style(app.pb2_btns[0], (pb2_st & SM_TOP) ? "cc-ctrl" : NULL);
    set_btn_style(app.pb2_btns[1], (pb2_st & SM_BOT) ? "cc-ctrl" : NULL);
    set_btn_style(app.pb2_btns[2], ((pb2_st & SM_ALL) == SM_ALL) ? "cc-ctrl" : NULL);
    set_btn_style(app.pb2_btns[3], (pb2_st & SM_PHASE) ? "cc-radio-active" : NULL);
    set_btn_style(app.pb2_btns[4], (pb2_st & SM_AUX) ? "cc-radio-active" : NULL);

    /* StackMatch III (Per-Unit) */
    uint8_t pb3_st = app.pb3_status[app.pb3_unit];
    uint8_t pb3_ants = pb3_st & 0x07;
    set_btn_style(app.pb3_btns[0], (pb3_st & SM_TOP) ? "cc-ctrl" : NULL);
    set_btn_style(app.pb3_btns[1], (pb3_st & SM_MID) ? "cc-ctrl" : NULL);
    set_btn_style(app.pb3_btns[2], (pb3_st & SM_BOT) ? "cc-ctrl" : NULL);
    set_btn_style(app.pb3_btns[3], (pb3_ants == SM_TOPMID) ? "cc-ctrl" : NULL);
    set_btn_style(app.pb3_btns[4], (pb3_ants == SM_TOPBOT) ? "cc-ctrl" : NULL);
    set_btn_style(app.pb3_btns[5], (pb3_ants == SM_MIDBOT) ? "cc-ctrl" : NULL);
    set_btn_style(app.pb3_btns[6], (pb3_ants == SM_ALL_3) ? "cc-ctrl" : NULL);
    set_btn_style(app.pb3_btns[7], (pb3_st & SM_AUX) ? "cc-radio-active" : NULL);

    /* 4-Square (Per-Unit) */
    uint8_t sq4_st = app.sq4_status[app.sq4_unit];
    for (int i = 0; i < 5; i++) {
        set_btn_style(app.sq4_btns[i], (sq4_st == (uint8_t)(i + 1)) ? "cc-ctrl" : NULL);
    }

    /* Shared Apex Loop (Per-Unit) */
    uint8_t sal_hdg = app.sal_heading[app.sal_unit];
    uint8_t sal_md  = app.sal_mode[app.sal_unit];
    for (int i = 0; i < 8; i++) {
        set_btn_style(app.sal_dir_btns[i], (sal_hdg == (uint8_t)i) ? "cc-radio-active" : NULL);
    }
    set_btn_style(app.sal_mode_btns[0], (sal_md == 1) ? "cc-ctrl" : NULL);
    set_btn_style(app.sal_mode_btns[1], (sal_md == 2) ? "cc-ctrl" : NULL);

    /* Status Label */
    if (app.lbl_status) {
        char st[256];
        const char *bname = (rs->band >= 1 && rs->band <= MAX_BANDS) ? BAND_NAMES[rs->band] : "None";
        snprintf(st, sizeof(st), "BM-5 #%u | R%d | Band: %s | Freq: %u kHz | Relays: 0x%04X | FW: %s",
                 app.bm5_unit, r, bname, rs->freq_khz, app.relay_mask,
                 app.fw_version[0] ? app.fw_version : "N/A");
        gtk_label_set_text(GTK_LABEL(app.lbl_status), st);
    }
}

/* =========================================================================
 * Main Window Callbacks
 * ========================================================================= */

static void on_connect_clicked(GtkButton *btn, gpointer data) {
    (void)btn; (void)data;
    if (app.fd >= 0) {
        g_source_remove(app.io_watch_id);
        close(app.fd);
        app.fd = -1;
        app.link_timeout_ticks = 0;
        gtk_button_set_label(GTK_BUTTON(app.btn_connect), "Connect");
        gtk_label_set_text(GTK_LABEL(app.lbl_link), "DISCONNECTED");
        gtk_widget_remove_css_class(app.lbl_link, "status-ok");
        log_msg("Serial port closed.");
        return;
    }

    guint sel_idx = gtk_drop_down_get_selected(GTK_DROP_DOWN(app.port_dropdown));
    const char *label = (sel_idx != GTK_INVALID_LIST_POSITION)
                        ? gtk_string_list_get_string(app.port_model, sel_idx)
                        : NULL;
    if (!label) label = "/dev/ttyUSB0";

    app.fd = open_serial_port(label, app.legacy_baud);
    if (app.fd < 0) {
        log_msg("Failed to open %s: %s", label, strerror(errno));
        return;
    }

    snprintf(app.saved_port, sizeof(app.saved_port), "%s", label);
    save_ini_settings();

    GIOChannel *ch = g_io_channel_unix_new(app.fd);
    g_io_channel_set_encoding(ch, NULL, NULL);
    app.io_watch_id = g_io_add_watch(ch, G_IO_IN | G_IO_HUP | G_IO_ERR, on_serial_io, NULL);
    g_io_channel_unref(ch);

    gtk_button_set_label(GTK_BUTTON(app.btn_connect), "Disconnect");
    gtk_label_set_text(GTK_LABEL(app.lbl_link), "CONNECTING...");
    log_msg("Opened %s at %s bps", app.saved_port, app.legacy_baud ? "9600" : "57600");

    send_raw_frame("[LINK]\r");
}

static void on_refresh_ports_clicked(GtkButton *btn, gpointer data) {
    (void)btn; (void)data;
    scan_serial_ports();
    log_msg("Serial port list refreshed.");
}

static void on_legacy_clicked(GtkButton *btn, gpointer data) {
    (void)btn; (void)data;
    app.legacy_baud = !app.legacy_baud;
    gtk_button_set_label(GTK_BUTTON(app.btn_legacy), app.legacy_baud ? "9600 bps" : "57600 bps");
    set_btn_style(app.btn_legacy, app.legacy_baud ? "cc-orange" : NULL);
    if (app.fd >= 0) {
        set_serial_baud(app.fd, app.legacy_baud);
        log_msg("Changed active baud rate to %s bps", app.legacy_baud ? "9600" : "57600");
    }
    save_ini_settings();
}

static void on_unit_changed(GObject *obj, GParamSpec *pspec, gpointer data) {
    (void)pspec;
    int which = GPOINTER_TO_INT(data);
    uint8_t val = (uint8_t)(gtk_drop_down_get_selected(GTK_DROP_DOWN(obj)) + 1);
    switch (which) {
        case 0:
            app.bm5_unit = val;
            if (app.fd >= 0) {
                uint8_t zero = 0x00;
                uint8_t addr = BASE_BM5 + app.bm5_unit;
                send_shacklan_cmd(addr, CMD_GET_VERSION, NULL, 0);
                send_shacklan_cmd(addr, CMD_GET_ANTENNA_NAME, &zero, 1);
                send_shacklan_cmd(addr, CMD_GET_SIMPLE_ANT, NULL, 0);
            }
            break;
        case 1: app.pb2_unit = val; break;
        case 2: app.pb3_unit = val; break;
        case 3: app.sq4_unit = val; break;
        case 4: app.sal_unit = val; break;
        default: break;
    }
    save_ini_settings();
    refresh_ui();
}

static void on_radio_clicked(GtkButton *btn, gpointer data) {
    (void)btn;
    app.current_radio = GPOINTER_TO_INT(data);
    refresh_ui();
}

static void on_auto_clicked(GtkButton *btn, gpointer data) {
    (void)btn; (void)data;
    RadioState *rs = &app.radios[app.current_radio];
    rs->auto_mode = !rs->auto_mode;
    if (rs->auto_mode) {
        uint8_t rad = (uint8_t)app.current_radio;
        send_shacklan_cmd(BASE_BM5 + app.bm5_unit, CMD_SET_AUTO_MODE, &rad, 1);
        if (rs->radio_band > 0) {
            rs->band = rs->radio_band;
            rs->ant_mask = rs->last_mask[rs->band];
        }
    }
    refresh_ui();
    send_radio_state_commands();
}

static void on_mode_clicked(GtkButton *btn, gpointer data) {
    (void)btn; (void)data;
    app.macro_mode = !app.macro_mode;
    save_ini_settings();
    refresh_ui();
}

static void on_multi_clicked(GtkButton *btn, gpointer data) {
    (void)btn; (void)data;
    app.multi_select = !app.multi_select;
    refresh_ui();
}

static void on_band_clicked(GtkButton *btn, gpointer data) {
    (void)btn;
    int b = GPOINTER_TO_INT(data);
    RadioState *rs = &app.radios[app.current_radio];
    rs->auto_mode = false;
    rs->band = b;
    if (rs->last_mask[b] != 0) rs->ant_mask = rs->last_mask[b];
    refresh_ui();
    send_radio_state_commands();
}

static void on_ant_clicked(GtkButton *btn, gpointer data) {
    (void)btn;
    int idx = GPOINTER_TO_INT(data);
    uint16_t bit = (uint16_t)(1U << idx);
    RadioState *rs = &app.radios[app.current_radio];
    rs->auto_mode = false;

    if (app.multi_select) {
        if ((rs->ant_mask & bit) && __builtin_popcount(rs->ant_mask) > 1) {
            rs->ant_mask ^= bit;
        } else {
            rs->ant_mask |= bit;
        }
    } else {
        rs->ant_mask = bit;
    }
    if (rs->band >= 1 && rs->band <= MAX_BANDS) {
        rs->last_mask[rs->band] = rs->ant_mask;
    }
    refresh_ui();
    send_radio_state_commands();
}

static void on_rx_ant_clicked(GtkButton *btn, gpointer data) {
    (void)btn;
    int idx = GPOINTER_TO_INT(data);
    app.radios[app.current_radio].rx_mask = (uint16_t)(1U << idx);
    refresh_ui();
    send_radio_state_commands();
}

static void on_pb2_clicked(GtkButton *btn, gpointer data) {
    (void)btn;
    uint8_t cmd_byte = (uint8_t)GPOINTER_TO_INT(data);
    uint8_t st = app.pb2_status[app.pb2_unit];
    if (cmd_byte == 0x32) cmd_byte = (st & SM_PHASE) ? 0x32 : 0x33;
    if (cmd_byte == 0x30) cmd_byte = (st & SM_AUX) ? 0x30 : 0x31;
    send_shacklan_cmd(BASE_STACK_MATCH2 + app.pb2_unit, CMD_SET_STACK_MATCH, &cmd_byte, 1);
}

static void on_pb3_clicked(GtkButton *btn, gpointer data) {
    (void)btn;
    uint8_t cmd_byte = (uint8_t)GPOINTER_TO_INT(data);
    uint8_t st = app.pb3_status[app.pb3_unit];
    if (cmd_byte == 0x30) cmd_byte = (st & SM_AUX) ? 0x30 : 0x31;
    send_shacklan_cmd(BASE_STACK_MATCH + app.pb3_unit, CMD_SET_STACK_MATCH, &cmd_byte, 1);
}

static void on_sq4_clicked(GtkButton *btn, gpointer data) {
    (void)btn;
    uint8_t dir = (uint8_t)GPOINTER_TO_INT(data);
    send_shacklan_cmd(BASE_FOUR_SQUARE + app.sq4_unit, CMD_SET_FOUR_SQUARE, &dir, 1);
}

static void on_sal_clicked(GtkButton *btn, gpointer data) {
    (void)btn;
    uint8_t val = (uint8_t)GPOINTER_TO_INT(data);
    send_shacklan_cmd(BASE_SHARED_APEX + app.sal_unit, CMD_SET_SHARED_APEX, &val, 1);
}

static void on_open_band_table(GtkButton *btn, gpointer data) {
    (void)btn; (void)data;
    show_band_table_dialog(GTK_WINDOW(app.window));
}

static void on_open_relays(GtkButton *btn, gpointer data) {
    (void)btn; (void)data;
    show_relay_matrix_dialog(GTK_WINDOW(app.window));
}

static void on_open_segments(GtkButton *btn, gpointer data) {
    (void)btn; (void)data;
    show_segments_dialog(GTK_WINDOW(app.window));
}

static gboolean on_heartbeat_tick(gpointer data) {
    (void)data;
    app.seq_tick++;

    if (app.link_timeout_ticks > 0) {
        app.link_timeout_ticks--;
        if (app.link_timeout_ticks == 0 && app.fd >= 0) {
            gtk_label_set_text(GTK_LABEL(app.lbl_link), "LINK TIMEOUT");
            gtk_widget_remove_css_class(app.lbl_link, "status-ok");
        }
    }

    if (app.fd >= 0 && (app.seq_tick % 9) == 0) {
        send_raw_frame("[LINK]\r");
    }
    if (app.fd >= 0 && app.macro_mode && (app.seq_tick % 6) == 0) {
        send_radio_state_commands();
    }
    return TRUE;
}

static GtkWidget *make_cc_button(const char *label, GCallback cb, gpointer data) {
    GtkWidget *btn = gtk_button_new_with_label(label);
    gtk_widget_add_css_class(btn, "cc-btn");
    if (cb) g_signal_connect(btn, "clicked", cb, data);
    return btn;
}

static GtkWidget *make_unit_dropdown(uint8_t initial_unit, int which_id) {
    GtkStringList *m = gtk_string_list_new(NULL);
    gtk_string_list_append(m, "#1");
    gtk_string_list_append(m, "#2");
    gtk_string_list_append(m, "#3");
    gtk_string_list_append(m, "#4");
    GtkWidget *dd = gtk_drop_down_new(G_LIST_MODEL(m), NULL);
    guint idx = (initial_unit >= 1 && initial_unit <= MAX_UNITS) ? (guint)(initial_unit - 1) : 0;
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

static void activate(GtkApplication *gtk_app, gpointer data) {
    (void)data;
    GtkCssProvider *provider = gtk_css_provider_new();
    gtk_css_provider_load_from_string(provider, APP_CSS);
    gtk_style_context_add_provider_for_display(
        gdk_display_get_default(), GTK_STYLE_PROVIDER(provider),
        GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);

    app.window = gtk_application_window_new(gtk_app);
    gtk_window_set_title(GTK_WINDOW(app.window), "ShackLAN ControlCenter (Linux GTK4)");
    gtk_window_set_default_size(GTK_WINDOW(app.window), 1320, 760);

    GtkWidget *root = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
    gtk_widget_set_margin_start(root, 10);
    gtk_widget_set_margin_end(root, 10);
    gtk_widget_set_margin_top(root, 10);
    gtk_widget_set_margin_bottom(root, 10);
    gtk_window_set_child(GTK_WINDOW(app.window), root);

    /* --- Top Communications & Configuration Toolbar --- */
    GtkWidget *top_bar = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    gtk_box_append(GTK_BOX(root), top_bar);

    app.port_model = gtk_string_list_new(NULL);
    app.port_dropdown = gtk_drop_down_new(G_LIST_MODEL(app.port_model), NULL);
    scan_serial_ports();
    gtk_box_append(GTK_BOX(top_bar), app.port_dropdown);

    gtk_box_append(GTK_BOX(top_bar), make_cc_button("Refresh", G_CALLBACK(on_refresh_ports_clicked), NULL));

    app.btn_connect = make_cc_button("Connect", G_CALLBACK(on_connect_clicked), NULL);
    gtk_box_append(GTK_BOX(top_bar), app.btn_connect);

    app.btn_legacy = make_cc_button(app.legacy_baud ? "9600 bps" : "57600 bps",
                                    G_CALLBACK(on_legacy_clicked), NULL);
    if (app.legacy_baud) set_btn_style(app.btn_legacy, "cc-orange");
    gtk_box_append(GTK_BOX(top_bar), app.btn_legacy);

    app.lbl_link = gtk_label_new("DISCONNECTED");
    gtk_widget_add_css_class(app.lbl_link, "status-pill");
    gtk_box_append(GTK_BOX(top_bar), app.lbl_link);

    GtkWidget *spacer = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
    gtk_widget_set_hexpand(spacer, TRUE);
    gtk_box_append(GTK_BOX(top_bar), spacer);

    gtk_box_append(GTK_BOX(top_bar), gtk_label_new("BM-5:"));
    gtk_box_append(GTK_BOX(top_bar), make_unit_dropdown(app.bm5_unit, 0));

    gtk_box_append(GTK_BOX(top_bar), make_cc_button("Band Table", G_CALLBACK(on_open_band_table), NULL));
    gtk_box_append(GTK_BOX(top_bar), make_cc_button("Relay Matrix", G_CALLBACK(on_open_relays), NULL));
    gtk_box_append(GTK_BOX(top_bar), make_cc_button("Freq Segments", G_CALLBACK(on_open_segments), NULL));

    app.btn_mode = make_cc_button("Mode: Direct", G_CALLBACK(on_mode_clicked), NULL);
    gtk_box_append(GTK_BOX(top_bar), app.btn_mode);

    app.btn_multi = make_cc_button("Multi-Select", G_CALLBACK(on_multi_clicked), NULL);
    gtk_box_append(GTK_BOX(top_bar), app.btn_multi);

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
    for (int r = 1; r <= MAX_RADIOS; r++) {
        char lbl[32];
        snprintf(lbl, sizeof(lbl), "Radio %d", r);
        app.radio_btns[r] = make_cc_button(lbl, G_CALLBACK(on_radio_clicked), GINT_TO_POINTER(r));
        gtk_widget_set_hexpand(app.radio_btns[r], TRUE);
        gtk_box_append(GTK_BOX(radio_row), app.radio_btns[r]);
    }
    app.btn_auto = make_cc_button("AUTO", G_CALLBACK(on_auto_clicked), NULL);
    gtk_widget_set_hexpand(app.btn_auto, TRUE);
    gtk_box_append(GTK_BOX(radio_row), app.btn_auto);

    GtkWidget *band_row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 4);
    gtk_box_append(GTK_BOX(band_vbox), band_row);
    for (int b = 1; b <= MAX_BANDS; b++) {
        app.band_btns[b] = make_cc_button(BAND_NAMES[b], G_CALLBACK(on_band_clicked), GINT_TO_POINTER(b));
        gtk_widget_set_hexpand(app.band_btns[b], TRUE);
        gtk_box_append(GTK_BOX(band_row), app.band_btns[b]);
    }

    /* --- Middle Control Grid --- */
    GtkWidget *mid_grid = gtk_grid_new();
    gtk_grid_set_column_spacing(GTK_GRID(mid_grid), 8);
    gtk_grid_set_row_spacing(GTK_GRID(mid_grid), 8);
    gtk_box_append(GTK_BOX(root), mid_grid);

    /* 0: Main 12-Slot Antennas / Macros */
    GtkWidget *ant_frame = gtk_frame_new("Main Antennas / Macros (Slots 1-12)");
    gtk_widget_set_hexpand(ant_frame, TRUE);
    gtk_grid_attach(GTK_GRID(mid_grid), ant_frame, 0, 0, 1, 1);
    GtkWidget *ant_grid = gtk_grid_new();
    gtk_grid_set_column_spacing(GTK_GRID(ant_grid), 5);
    gtk_grid_set_row_spacing(GTK_GRID(ant_grid), 5);
    gtk_widget_set_margin_start(ant_grid, 8);
    gtk_widget_set_margin_end(ant_grid, 8);
    gtk_widget_set_margin_top(ant_grid, 6);
    gtk_widget_set_margin_bottom(ant_grid, 8);
    gtk_frame_set_child(GTK_FRAME(ant_frame), ant_grid);

    for (int i = 0; i < MAX_ANTENNAS; i++) {
        app.ant_btns[i] = make_cc_button(app.ant_labels[i], G_CALLBACK(on_ant_clicked), GINT_TO_POINTER(i));
        gtk_widget_set_hexpand(app.ant_btns[i], TRUE);
        gtk_grid_attach(GTK_GRID(ant_grid), app.ant_btns[i], i % 3, i / 3, 1, 1);
    }

    /* 1: RX 12-Slot Antennas */
    GtkWidget *rx_frame = gtk_frame_new("RX Antennas (Slots 1-12)");
    gtk_widget_set_hexpand(rx_frame, TRUE);
    gtk_grid_attach(GTK_GRID(mid_grid), rx_frame, 1, 0, 1, 1);
    GtkWidget *rx_grid = gtk_grid_new();
    gtk_grid_set_column_spacing(GTK_GRID(rx_grid), 5);
    gtk_grid_set_row_spacing(GTK_GRID(rx_grid), 5);
    gtk_widget_set_margin_start(rx_grid, 8);
    gtk_widget_set_margin_end(rx_grid, 8);
    gtk_widget_set_margin_top(rx_grid, 6);
    gtk_widget_set_margin_bottom(rx_grid, 8);
    gtk_frame_set_child(GTK_FRAME(rx_frame), rx_grid);

    for (int i = 0; i < MAX_ANTENNAS; i++) {
        app.rx_btns[i] = make_cc_button(app.ant_labels[i], G_CALLBACK(on_rx_ant_clicked), GINT_TO_POINTER(i));
        gtk_widget_set_hexpand(app.rx_btns[i], TRUE);
        gtk_grid_attach(GTK_GRID(rx_grid), app.rx_btns[i], i % 3, i / 3, 1, 1);
    }

    /* 2: StackMatch II (PB-2, Base $B0) with Unit ID selector */
    GtkWidget *pb2_frame = make_unit_frame("StackMatch II", app.pb2_unit, 1);
    gtk_grid_attach(GTK_GRID(mid_grid), pb2_frame, 2, 0, 1, 1);
    GtkWidget *pb2_vbox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 5);
    gtk_widget_set_margin_start(pb2_vbox, 8);
    gtk_widget_set_margin_end(pb2_vbox, 8);
    gtk_widget_set_margin_top(pb2_vbox, 6);
    gtk_widget_set_margin_bottom(pb2_vbox, 8);
    gtk_frame_set_child(GTK_FRAME(pb2_frame), pb2_vbox);

    app.pb2_btns[0] = make_cc_button("Top", G_CALLBACK(on_pb2_clicked), GINT_TO_POINTER(SM_TOP));
    app.pb2_btns[1] = make_cc_button("Bottom", G_CALLBACK(on_pb2_clicked), GINT_TO_POINTER(SM_BOT));
    app.pb2_btns[2] = make_cc_button("All", G_CALLBACK(on_pb2_clicked), GINT_TO_POINTER(SM_ALL));
    app.pb2_btns[3] = make_cc_button("Phase", G_CALLBACK(on_pb2_clicked), GINT_TO_POINTER(0x32));
    app.pb2_btns[4] = make_cc_button("Aux", G_CALLBACK(on_pb2_clicked), GINT_TO_POINTER(0x30));
    for (int i = 0; i < 5; i++) gtk_box_append(GTK_BOX(pb2_vbox), app.pb2_btns[i]);

    /* 3: StackMatch III (PB-3, Base $78) with Unit ID selector */
    GtkWidget *pb3_frame = make_unit_frame("StackMatch III", app.pb3_unit, 2);
    gtk_grid_attach(GTK_GRID(mid_grid), pb3_frame, 3, 0, 1, 1);
    GtkWidget *pb3_grid = gtk_grid_new();
    gtk_grid_set_column_spacing(GTK_GRID(pb3_grid), 5);
    gtk_grid_set_row_spacing(GTK_GRID(pb3_grid), 5);
    gtk_widget_set_margin_start(pb3_grid, 8);
    gtk_widget_set_margin_end(pb3_grid, 8);
    gtk_widget_set_margin_top(pb3_grid, 6);
    gtk_widget_set_margin_bottom(pb3_grid, 8);
    gtk_frame_set_child(GTK_FRAME(pb3_frame), pb3_grid);

    app.pb3_btns[0] = make_cc_button("Top", G_CALLBACK(on_pb3_clicked), GINT_TO_POINTER(SM_TOP));
    app.pb3_btns[1] = make_cc_button("Mid", G_CALLBACK(on_pb3_clicked), GINT_TO_POINTER(SM_MID));
    app.pb3_btns[2] = make_cc_button("Bot", G_CALLBACK(on_pb3_clicked), GINT_TO_POINTER(SM_BOT));
    app.pb3_btns[3] = make_cc_button("Top+Mid", G_CALLBACK(on_pb3_clicked), GINT_TO_POINTER(SM_TOPMID));
    app.pb3_btns[4] = make_cc_button("Top+Bot", G_CALLBACK(on_pb3_clicked), GINT_TO_POINTER(SM_TOPBOT));
    app.pb3_btns[5] = make_cc_button("Mid+Bot", G_CALLBACK(on_pb3_clicked), GINT_TO_POINTER(SM_MIDBOT));
    app.pb3_btns[6] = make_cc_button("All (3)", G_CALLBACK(on_pb3_clicked), GINT_TO_POINTER(SM_ALL_3));
    app.pb3_btns[7] = make_cc_button("Aux", G_CALLBACK(on_pb3_clicked), GINT_TO_POINTER(0x30));

    gtk_grid_attach(GTK_GRID(pb3_grid), app.pb3_btns[0], 0, 0, 1, 1);
    gtk_grid_attach(GTK_GRID(pb3_grid), app.pb3_btns[3], 1, 0, 1, 1);
    gtk_grid_attach(GTK_GRID(pb3_grid), app.pb3_btns[1], 0, 1, 1, 1);
    gtk_grid_attach(GTK_GRID(pb3_grid), app.pb3_btns[4], 1, 1, 1, 1);
    gtk_grid_attach(GTK_GRID(pb3_grid), app.pb3_btns[2], 0, 2, 1, 1);
    gtk_grid_attach(GTK_GRID(pb3_grid), app.pb3_btns[5], 1, 2, 1, 1);
    gtk_grid_attach(GTK_GRID(pb3_grid), app.pb3_btns[6], 0, 3, 1, 1);
    gtk_grid_attach(GTK_GRID(pb3_grid), app.pb3_btns[7], 1, 3, 1, 1);

    /* 4: 4-Square (Base $70) with Unit ID selector */
    GtkWidget *sq4_frame = make_unit_frame("Four Square", app.sq4_unit, 3);
    gtk_grid_attach(GTK_GRID(mid_grid), sq4_frame, 4, 0, 1, 1);
    GtkWidget *sq4_grid = gtk_grid_new();
    gtk_grid_set_column_spacing(GTK_GRID(sq4_grid), 5);
    gtk_grid_set_row_spacing(GTK_GRID(sq4_grid), 5);
    gtk_widget_set_margin_start(sq4_grid, 8);
    gtk_widget_set_margin_end(sq4_grid, 8);
    gtk_widget_set_margin_top(sq4_grid, 6);
    gtk_widget_set_margin_bottom(sq4_grid, 8);
    gtk_frame_set_child(GTK_FRAME(sq4_frame), sq4_grid);

    app.sq4_btns[0] = make_cc_button("NW", G_CALLBACK(on_sq4_clicked), GINT_TO_POINTER(0x02));
    app.sq4_btns[1] = make_cc_button("NE", G_CALLBACK(on_sq4_clicked), GINT_TO_POINTER(0x03));
    app.sq4_btns[2] = make_cc_button("SW", G_CALLBACK(on_sq4_clicked), GINT_TO_POINTER(0x01));
    app.sq4_btns[3] = make_cc_button("SE", G_CALLBACK(on_sq4_clicked), GINT_TO_POINTER(0x04));
    app.sq4_btns[4] = make_cc_button("Omni", G_CALLBACK(on_sq4_clicked), GINT_TO_POINTER(0x05));
    gtk_grid_attach(GTK_GRID(sq4_grid), app.sq4_btns[0], 0, 0, 1, 1);
    gtk_grid_attach(GTK_GRID(sq4_grid), app.sq4_btns[1], 1, 0, 1, 1);
    gtk_grid_attach(GTK_GRID(sq4_grid), app.sq4_btns[2], 0, 1, 1, 1);
    gtk_grid_attach(GTK_GRID(sq4_grid), app.sq4_btns[3], 1, 1, 1, 1);
    gtk_grid_attach(GTK_GRID(sq4_grid), app.sq4_btns[4], 0, 2, 2, 1);

    /* 5: Shared Apex Loop (Base $98) with Unit ID selector */
    GtkWidget *sal_frame = make_unit_frame("Shared Apex", app.sal_unit, 4);
    gtk_grid_attach(GTK_GRID(mid_grid), sal_frame, 5, 0, 1, 1);
    GtkWidget *sal_grid = gtk_grid_new();
    gtk_grid_set_column_spacing(GTK_GRID(sal_grid), 4);
    gtk_grid_set_row_spacing(GTK_GRID(sal_grid), 4);
    gtk_widget_set_margin_start(sal_grid, 8);
    gtk_widget_set_margin_end(sal_grid, 8);
    gtk_widget_set_margin_top(sal_grid, 6);
    gtk_widget_set_margin_bottom(sal_grid, 8);
    gtk_frame_set_child(GTK_FRAME(sal_frame), sal_grid);

    const char *sal_lbls[8]   = { "NE", "E", "SE", "S", "SW", "W", "NW", "N" };
    const uint8_t sal_cmds[8] = { 0x11, 0x12, 0x13, 0x14, 0x15, 0x16, 0x17, 0x10 };
    const int sal_pos[8][2]   = { {2,0}, {2,1}, {2,2}, {1,2}, {0,2}, {0,1}, {0,0}, {1,0} };
    for (int i = 0; i < 8; i++) {
        app.sal_dir_btns[i] = make_cc_button(sal_lbls[i], G_CALLBACK(on_sal_clicked), GINT_TO_POINTER(sal_cmds[i]));
        gtk_grid_attach(GTK_GRID(sal_grid), app.sal_dir_btns[i], sal_pos[i][0], sal_pos[i][1], 1, 1);
    }
    app.sal_mode_btns[0] = make_cc_button("Uni", G_CALLBACK(on_sal_clicked), GINT_TO_POINTER(0x03));
    app.sal_mode_btns[1] = make_cc_button("Bi", G_CALLBACK(on_sal_clicked), GINT_TO_POINTER(0x04));
    app.sal_mode_btns[2] = make_cc_button("Flip", G_CALLBACK(on_sal_clicked), GINT_TO_POINTER(0x05));
    gtk_grid_attach(GTK_GRID(sal_grid), app.sal_mode_btns[0], 0, 3, 1, 1);
    gtk_grid_attach(GTK_GRID(sal_grid), app.sal_mode_btns[1], 1, 3, 1, 1);
    gtk_grid_attach(GTK_GRID(sal_grid), app.sal_mode_btns[2], 2, 3, 1, 1);

    /* --- 16-LED Relay / Active Output Monitor --- */
    GtkWidget *led_frame = gtk_frame_new("Active Relays / Output Monitor (RC-16 / BM-5)");
    gtk_box_append(GTK_BOX(root), led_frame);
    GtkWidget *led_box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 4);
    gtk_widget_set_margin_start(led_box, 8);
    gtk_widget_set_margin_end(led_box, 8);
    gtk_widget_set_margin_top(led_box, 6);
    gtk_widget_set_margin_bottom(led_box, 6);
    gtk_frame_set_child(GTK_FRAME(led_frame), led_box);

    for (int i = 0; i < MAX_RELAYS; i++) {
        char num[8];
        snprintf(num, sizeof(num), "%d", i + 1);
        app.relay_leds[i] = gtk_label_new(num);
        gtk_widget_set_hexpand(app.relay_leds[i], TRUE);
        gtk_widget_set_size_request(app.relay_leds[i], -1, 24);
        gtk_widget_add_css_class(app.relay_leds[i], "led-off");
        gtk_box_append(GTK_BOX(led_box), app.relay_leds[i]);
    }

    /* --- Status Bar & Bus Monitor Log --- */
    app.lbl_status = gtk_label_new("Ready");
    gtk_label_set_xalign(GTK_LABEL(app.lbl_status), 0.0f);
    gtk_box_append(GTK_BOX(root), app.lbl_status);

    GtkWidget *log_frame = gtk_frame_new("ShackLAN Bus Monitor");
    gtk_widget_set_vexpand(log_frame, TRUE);
    gtk_box_append(GTK_BOX(root), log_frame);

    GtkWidget *scroll = gtk_scrolled_window_new();
    gtk_widget_set_margin_start(scroll, 6);
    gtk_widget_set_margin_end(scroll, 6);
    gtk_widget_set_margin_top(scroll, 4);
    gtk_widget_set_margin_bottom(scroll, 6);
    gtk_frame_set_child(GTK_FRAME(log_frame), scroll);

    app.log_view = gtk_text_view_new();
    gtk_text_view_set_editable(GTK_TEXT_VIEW(app.log_view), FALSE);
    gtk_text_view_set_cursor_visible(GTK_TEXT_VIEW(app.log_view), FALSE);
    app.log_buf = gtk_text_view_get_buffer(GTK_TEXT_VIEW(app.log_view));
    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(scroll), app.log_view);

    g_timeout_add(250, on_heartbeat_tick, NULL);
    refresh_ui();
    log_msg("Ready. Settings stored in ~/.config/shacklan_cc/shacklan_cc.ini");
    gtk_window_present(GTK_WINDOW(app.window));
}

int main(int argc, char **argv) {
    memset(&app, 0, sizeof(app));
    app.fd = -1;
    app.current_radio = 1;
    app.bm5_unit = 1;
    app.pb2_unit = 1;
    app.pb3_unit = 1;
    app.sq4_unit = 1;
    app.sal_unit = 1;
    app.macro_mode = false;

    const char *defaults[MAX_ANTENNAS] = {
        "Ant 1", "Ant 2", "Ant 3", "Ant 4", "Ant 5", "Ant 6",
        "Ant 7", "Ant 8", "Ant 9", "Ant 10", "Ant 11", "Ant 12"
    };
    for (int i = 0; i < MAX_ANTENNAS; i++) {
        snprintf(app.ant_labels[i], sizeof(app.ant_labels[i]), "%s", defaults[i]);
    }
    for (int r = 1; r <= MAX_RADIOS; r++) {
        app.radios[r].auto_mode = true;
        app.radios[r].band = 5;
        app.radios[r].ant_mask = 0x08;
        app.radios[r].last_mask[5] = 0x08;
    }

    load_ini_settings();

    GtkApplication *gtk_app = gtk_application_new("org.shacklan.controlcenter", G_APPLICATION_DEFAULT_FLAGS);
    g_signal_connect(gtk_app, "activate", G_CALLBACK(activate), NULL);
    int status = g_application_run(G_APPLICATION(gtk_app), argc, argv);
    if (app.fd >= 0) close(app.fd);
    g_object_unref(gtk_app);
    return status;
}
