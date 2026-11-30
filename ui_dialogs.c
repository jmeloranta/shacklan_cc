#include "shacklan_cc.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static GtkWidget *dlg_band_table = NULL;
static GtkDropDown *simple_dd[MAX_BANDS + 1];
static GtkDropDown *complex_dd[MAX_OPTIONS];
static GtkEntry    *name_entries[MAX_ANTENNAS];
static int bt_radio = 1, bt_band = 5;

static GtkWidget *dlg_relays = NULL;
static GtkToggleButton *relay_toggles[MAX_OPTIONS][MAX_RELAYS];
static int rm_radio = 1, rm_band = 5;

static GtkWidget *dlg_segments = NULL;
static GtkEntry *seg_lo_entries[MAX_SEGMENTS + 1];
static GtkEntry *seg_hi_entries[MAX_SEGMENTS + 1];

static GtkStringList *build_slot_model(void) {
    GtkStringList *m = gtk_string_list_new(NULL);
    gtk_string_list_append(m, "0: None");
    for (int s = 1; s <= MAX_ANTENNAS; s++) {
        char buf[64];
        snprintf(buf, sizeof(buf), "%d: %s", s, app.ant_labels[s - 1]);
        gtk_string_list_append(m, buf);
    }
    return m;
}

static void sync_band_table_widgets(void) {
    if (!dlg_band_table) return;
    for (int b = 1; b <= MAX_BANDS; b++) {
        guint sel = app.simple_table[b] <= MAX_ANTENNAS ? app.simple_table[b] : 0;
        gtk_drop_down_set_selected(simple_dd[b], sel);
    }
    for (int opt = 0; opt < MAX_OPTIONS; opt++) {
        uint8_t v = app.complex_table[bt_radio][bt_band][opt];
        gtk_drop_down_set_selected(complex_dd[opt], v <= MAX_ANTENNAS ? v : 0);
    }
    for (int s = 0; s < MAX_ANTENNAS; s++) {
        gtk_editable_set_text(GTK_EDITABLE(name_entries[s]), app.ant_labels[s]);
    }
}

static void sync_relay_widgets(void) {
    if (!dlg_relays) return;
    for (int opt = 0; opt < MAX_OPTIONS; opt++) {
        uint16_t mask = app.relay_matrix[rm_radio][rm_band][opt];
        for (int r = 0; r < MAX_RELAYS; r++) {
            gtk_toggle_button_set_active(relay_toggles[opt][r], (mask & (1U << r)) != 0);
        }
    }
}

static void sync_segment_widgets(void) {
    if (!dlg_segments) return;
    for (int s = 1; s <= MAX_SEGMENTS; s++) {
        char lo[16], hi[16];
        snprintf(lo, sizeof(lo), "%u", app.seg_lower[s]);
        snprintf(hi, sizeof(hi), "%u", app.seg_upper[s]);
        gtk_editable_set_text(GTK_EDITABLE(seg_lo_entries[s]), lo);
        gtk_editable_set_text(GTK_EDITABLE(seg_hi_entries[s]), hi);
    }
}

void dialogs_on_packet(uint8_t cmd, const uint8_t *payload, size_t plen) {
    (void)payload;
    (void)plen;
    switch (cmd) {
        case MSG_SIMPLE_ANT_DATA:
        case MSG_SIMPLE_ANT_UPDATED:
        case MSG_COMPLEX_ANT_DATA:
        case MSG_COMPLEX_ANT_UPDATED:
        case MSG_ANTENNA_NAME:
            sync_band_table_widgets();
            break;
        case MSG_RELAY_CONFIG:
        case MSG_RELAY_CONFIG_UPD:
            sync_relay_widgets();
            break;
        case MSG_SEGMENT_DATA:
        case MSG_SEGMENT_DATA_UPD:
            sync_segment_widgets();
            break;
        default:
            break;
    }
}

static void on_bt_read_simple(GtkButton *btn, gpointer data) {
    (void)btn; (void)data;
    send_shacklan_cmd(BASE_BM5 + app.bm5_unit, CMD_GET_SIMPLE_ANT, NULL, 0);
}

static void on_bt_save_simple(GtkButton *btn, gpointer data) {
    (void)btn; (void)data;
    uint8_t payload[MAX_BANDS];
    for (int b = 1; b <= MAX_BANDS; b++) {
        guint sel = gtk_drop_down_get_selected(simple_dd[b]);
        app.simple_table[b] = (uint8_t)sel;
        payload[b - 1] = (uint8_t)sel;
    }
    send_shacklan_cmd(BASE_BM5 + app.bm5_unit, CMD_SET_SIMPLE_ANT, payload, MAX_BANDS);
}

static void on_bt_rad_band_changed(GObject *obj, GParamSpec *pspec, gpointer data) {
    (void)pspec;
    int kind = GPOINTER_TO_INT(data);
    guint sel = gtk_drop_down_get_selected(GTK_DROP_DOWN(obj));
    if (kind == 1) bt_radio = (int)sel + 1;
    if (kind == 2) bt_band  = (int)sel + 1;
    uint8_t req[2] = { (uint8_t)bt_radio, (uint8_t)bt_band };
    send_shacklan_cmd(BASE_BM5 + app.bm5_unit, CMD_GET_ANT_CONFIG8, req, 2);
    sync_band_table_widgets();
}

static void on_bt_save_complex(GtkButton *btn, gpointer data) {
    (void)btn; (void)data;
    uint8_t payload[2 + MAX_OPTIONS];
    payload[0] = (uint8_t)bt_radio;
    payload[1] = (uint8_t)bt_band;
    for (int opt = 0; opt < MAX_OPTIONS; opt++) {
        guint sel = gtk_drop_down_get_selected(complex_dd[opt]);
        app.complex_table[bt_radio][bt_band][opt] = (uint8_t)sel;
        payload[2 + opt] = (uint8_t)sel;
    }
    send_shacklan_cmd(BASE_BM5 + app.bm5_unit, CMD_SET_ANT_CONFIG8, payload, sizeof(payload));
}

static void on_bt_save_names(GtkButton *btn, gpointer data) {
    (void)btn; (void)data;
    uint8_t addr = BASE_BM5 + app.bm5_unit;
    for (int s = 0; s < MAX_ANTENNAS; s++) {
        const char *txt = gtk_editable_get_text(GTK_EDITABLE(name_entries[s]));
        snprintf(app.ant_labels[s], sizeof(app.ant_labels[s]), "%s", txt);
        uint8_t payload[11];
        payload[0] = (uint8_t)(s + 1);
        memset(&payload[1], ' ', 10);
        size_t len = strlen(txt);
        if (len > 10) len = 10;
        memcpy(&payload[1], txt, len);
        send_shacklan_cmd(addr, CMD_SET_ANTENNA_NAME, payload, 11);
    }
    save_ini_settings();
    refresh_ui();
}

static void on_bt_destroy(GtkWidget *w, gpointer data) {
    (void)w; (void)data;
    dlg_band_table = NULL;
}

void show_band_table_dialog(GtkWindow *parent) {
    if (dlg_band_table) {
        gtk_window_present(GTK_WINDOW(dlg_band_table));
        return;
    }

    dlg_band_table = gtk_window_new();
    gtk_window_set_title(GTK_WINDOW(dlg_band_table), "Bandmaster V - Band Tables & Antenna Names");
    gtk_window_set_transient_for(GTK_WINDOW(dlg_band_table), parent);
    gtk_window_set_default_size(GTK_WINDOW(dlg_band_table), 880, 520);
    g_signal_connect(dlg_band_table, "destroy", G_CALLBACK(on_bt_destroy), NULL);

    GtkWidget *hbox = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
    gtk_widget_set_margin_start(hbox, 10);
    gtk_widget_set_margin_end(hbox, 10);
    gtk_widget_set_margin_top(hbox, 10);
    gtk_widget_set_margin_bottom(hbox, 10);
    gtk_window_set_child(GTK_WINDOW(dlg_band_table), hbox);

    GtkWidget *f_simp = gtk_frame_new("Simple 12-Band Table ($0A/$09)");
    gtk_widget_set_hexpand(f_simp, TRUE);
    gtk_box_append(GTK_BOX(hbox), f_simp);
    GtkWidget *g_simp = gtk_grid_new();
    gtk_grid_set_row_spacing(GTK_GRID(g_simp), 4);
    gtk_grid_set_column_spacing(GTK_GRID(g_simp), 6);
    gtk_widget_set_margin_start(g_simp, 8);
    gtk_widget_set_margin_end(g_simp, 8);
    gtk_widget_set_margin_top(g_simp, 6);
    gtk_widget_set_margin_bottom(g_simp, 8);
    gtk_frame_set_child(GTK_FRAME(f_simp), g_simp);

    for (int b = 1; b <= MAX_BANDS; b++) {
        gtk_grid_attach(GTK_GRID(g_simp), gtk_label_new(BAND_NAMES[b]), 0, b - 1, 1, 1);
        GtkStringList *m = build_slot_model();
        simple_dd[b] = GTK_DROP_DOWN(gtk_drop_down_new(G_LIST_MODEL(m), NULL));
        gtk_widget_set_hexpand(GTK_WIDGET(simple_dd[b]), TRUE);
        gtk_grid_attach(GTK_GRID(g_simp), GTK_WIDGET(simple_dd[b]), 1, b - 1, 1, 1);
    }
    GtkWidget *btn_r_simp = gtk_button_new_with_label("Read ($0A)");
    GtkWidget *btn_s_simp = gtk_button_new_with_label("Save ($09)");
    g_signal_connect(btn_r_simp, "clicked", G_CALLBACK(on_bt_read_simple), NULL);
    g_signal_connect(btn_s_simp, "clicked", G_CALLBACK(on_bt_save_simple), NULL);
    gtk_grid_attach(GTK_GRID(g_simp), btn_r_simp, 0, MAX_BANDS, 1, 1);
    gtk_grid_attach(GTK_GRID(g_simp), btn_s_simp, 1, MAX_BANDS, 1, 1);

    GtkWidget *f_comp = gtk_frame_new("Complex 8-Option Table ($0B/$0C)");
    gtk_widget_set_hexpand(f_comp, TRUE);
    gtk_box_append(GTK_BOX(hbox), f_comp);
    GtkWidget *g_comp = gtk_grid_new();
    gtk_grid_set_row_spacing(GTK_GRID(g_comp), 4);
    gtk_grid_set_column_spacing(GTK_GRID(g_comp), 6);
    gtk_widget_set_margin_start(g_comp, 8);
    gtk_widget_set_margin_end(g_comp, 8);
    gtk_widget_set_margin_top(g_comp, 6);
    gtk_widget_set_margin_bottom(g_comp, 8);
    gtk_frame_set_child(GTK_FRAME(f_comp), g_comp);

    GtkStringList *rm = gtk_string_list_new(NULL);
    for (int r = 1; r <= MAX_RADIOS; r++) {
        char lbl[16];
        snprintf(lbl, sizeof(lbl), "Radio %d", r);
        gtk_string_list_append(rm, lbl);
    }
    GtkWidget *dd_r = gtk_drop_down_new(G_LIST_MODEL(rm), NULL);
    gtk_drop_down_set_selected(GTK_DROP_DOWN(dd_r), (guint)(bt_radio - 1));
    g_signal_connect(dd_r, "notify::selected", G_CALLBACK(on_bt_rad_band_changed), GINT_TO_POINTER(1));
    gtk_grid_attach(GTK_GRID(g_comp), dd_r, 0, 0, 1, 1);

    GtkStringList *bm = gtk_string_list_new(NULL);
    for (int b = 1; b <= MAX_BANDS; b++) gtk_string_list_append(bm, BAND_NAMES[b]);
    GtkWidget *dd_b = gtk_drop_down_new(G_LIST_MODEL(bm), NULL);
    gtk_drop_down_set_selected(GTK_DROP_DOWN(dd_b), (guint)(bt_band - 1));
    g_signal_connect(dd_b, "notify::selected", G_CALLBACK(on_bt_rad_band_changed), GINT_TO_POINTER(2));
    gtk_grid_attach(GTK_GRID(g_comp), dd_b, 1, 0, 1, 1);

    for (int opt = 0; opt < MAX_OPTIONS; opt++) {
        char lbl[24];
        snprintf(lbl, sizeof(lbl), "Choice %d", opt + 1);
        gtk_grid_attach(GTK_GRID(g_comp), gtk_label_new(lbl), 0, opt + 1, 1, 1);
        GtkStringList *m = build_slot_model();
        complex_dd[opt] = GTK_DROP_DOWN(gtk_drop_down_new(G_LIST_MODEL(m), NULL));
        gtk_widget_set_hexpand(GTK_WIDGET(complex_dd[opt]), TRUE);
        gtk_grid_attach(GTK_GRID(g_comp), GTK_WIDGET(complex_dd[opt]), 1, opt + 1, 1, 1);
    }
    GtkWidget *btn_s_comp = gtk_button_new_with_label("Save Complex ($0C)");
    g_signal_connect(btn_s_comp, "clicked", G_CALLBACK(on_bt_save_complex), NULL);
    gtk_grid_attach(GTK_GRID(g_comp), btn_s_comp, 0, MAX_OPTIONS + 1, 2, 1);

    GtkWidget *f_names = gtk_frame_new("Slot Names ($4D/$4E)");
    gtk_widget_set_hexpand(f_names, TRUE);
    gtk_box_append(GTK_BOX(hbox), f_names);
    GtkWidget *g_names = gtk_grid_new();
    gtk_grid_set_row_spacing(GTK_GRID(g_names), 4);
    gtk_grid_set_column_spacing(GTK_GRID(g_names), 6);
    gtk_widget_set_margin_start(g_names, 8);
    gtk_widget_set_margin_end(g_names, 8);
    gtk_widget_set_margin_top(g_names, 6);
    gtk_widget_set_margin_bottom(g_names, 8);
    gtk_frame_set_child(GTK_FRAME(f_names), g_names);

    for (int s = 0; s < MAX_ANTENNAS; s++) {
        char lbl[16];
        snprintf(lbl, sizeof(lbl), "Slot %02X", s + 1);
        gtk_grid_attach(GTK_GRID(g_names), gtk_label_new(lbl), 0, s, 1, 1);
        name_entries[s] = GTK_ENTRY(gtk_entry_new());
        gtk_entry_set_max_length(name_entries[s], 10);
        gtk_grid_attach(GTK_GRID(g_names), GTK_WIDGET(name_entries[s]), 1, s, 1, 1);
    }
    GtkWidget *btn_s_names = gtk_button_new_with_label("Save Names ($4E)");
    g_signal_connect(btn_s_names, "clicked", G_CALLBACK(on_bt_save_names), NULL);
    gtk_grid_attach(GTK_GRID(g_names), btn_s_names, 0, MAX_ANTENNAS, 2, 1);

    sync_band_table_widgets();
    send_shacklan_cmd(BASE_BM5 + app.bm5_unit, CMD_GET_SIMPLE_ANT, NULL, 0);
    gtk_window_present(GTK_WINDOW(dlg_band_table));
}

static void on_rm_selector_changed(GObject *obj, GParamSpec *pspec, gpointer data) {
    (void)pspec;
    int kind = GPOINTER_TO_INT(data);
    guint sel = gtk_drop_down_get_selected(GTK_DROP_DOWN(obj));
    if (kind == 1) rm_radio = (int)sel + 1;
    if (kind == 2) rm_band  = (int)sel + 1;
    uint8_t req[2] = { (uint8_t)rm_radio, (uint8_t)rm_band };
    send_shacklan_cmd(BASE_BM5 + app.bm5_unit, CMD_GET_RELAY_CONFIG, req, 2);
    sync_relay_widgets();
}

static void on_rm_read_clicked(GtkButton *btn, gpointer data) {
    (void)btn; (void)data;
    uint8_t req[2] = { (uint8_t)rm_radio, (uint8_t)rm_band };
    send_shacklan_cmd(BASE_BM5 + app.bm5_unit, CMD_GET_RELAY_CONFIG, req, 2);
}

static void on_rm_save_clicked(GtkButton *btn, gpointer data) {
    (void)btn; (void)data;
    uint8_t payload[2 + MAX_OPTIONS * 2];
    payload[0] = (uint8_t)rm_radio;
    payload[1] = (uint8_t)rm_band;
    for (int opt = 0; opt < MAX_OPTIONS; opt++) {
        uint16_t mask = 0;
        for (int r = 0; r < MAX_RELAYS; r++) {
            if (gtk_toggle_button_get_active(relay_toggles[opt][r])) {
                mask |= (uint16_t)(1U << r);
            }
        }
        app.relay_matrix[rm_radio][rm_band][opt] = mask;
        payload[2 + opt * 2]     = (uint8_t)(mask >> 8);
        payload[2 + opt * 2 + 1] = (uint8_t)(mask & 0xFF);
    }
    send_shacklan_cmd(BASE_BM5 + app.bm5_unit, CMD_SET_RELAY_CONFIG, payload, sizeof(payload));
}

static void on_rm_test_clicked(GtkButton *btn, gpointer data) {
    (void)btn;
    int opt = GPOINTER_TO_INT(data);
    uint16_t mask = 0;
    for (int r = 0; r < MAX_RELAYS; r++) {
        if (gtk_toggle_button_get_active(relay_toggles[opt][r])) {
            mask |= (uint16_t)(1U << r);
        }
    }
    uint8_t payload[2] = { (uint8_t)(mask >> 8), (uint8_t)(mask & 0xFF) };
    send_shacklan_cmd(BASE_BM5 + app.bm5_unit, CMD_TEST_RELAYS, payload, 2);
}

static void on_rm_destroy(GtkWidget *w, gpointer data) {
    (void)w; (void)data;
    dlg_relays = NULL;
}

void show_relay_matrix_dialog(GtkWindow *parent) {
    if (dlg_relays) {
        gtk_window_present(GTK_WINDOW(dlg_relays));
        return;
    }

    dlg_relays = gtk_window_new();
    gtk_window_set_title(GTK_WINDOW(dlg_relays), "16-Relay Matrix Editor ($0F Read / $0E Save / $2C Test)");
    gtk_window_set_transient_for(GTK_WINDOW(dlg_relays), parent);
    gtk_window_set_default_size(GTK_WINDOW(dlg_relays), 960, 420);
    g_signal_connect(dlg_relays, "destroy", G_CALLBACK(on_rm_destroy), NULL);

    GtkWidget *vbox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
    gtk_widget_set_margin_start(vbox, 10);
    gtk_widget_set_margin_end(vbox, 10);
    gtk_widget_set_margin_top(vbox, 10);
    gtk_widget_set_margin_bottom(vbox, 10);
    gtk_window_set_child(GTK_WINDOW(dlg_relays), vbox);

    GtkWidget *top = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    gtk_box_append(GTK_BOX(vbox), top);

    GtkStringList *rm = gtk_string_list_new(NULL);
    for (int r = 1; r <= MAX_RADIOS; r++) {
        char lbl[16];
        snprintf(lbl, sizeof(lbl), "Radio %d", r);
        gtk_string_list_append(rm, lbl);
    }
    GtkWidget *dd_r = gtk_drop_down_new(G_LIST_MODEL(rm), NULL);
    gtk_drop_down_set_selected(GTK_DROP_DOWN(dd_r), (guint)(rm_radio - 1));
    g_signal_connect(dd_r, "notify::selected", G_CALLBACK(on_rm_selector_changed), GINT_TO_POINTER(1));
    gtk_box_append(GTK_BOX(top), dd_r);

    GtkStringList *bm = gtk_string_list_new(NULL);
    for (int b = 1; b <= MAX_BANDS; b++) gtk_string_list_append(bm, BAND_NAMES[b]);
    GtkWidget *dd_b = gtk_drop_down_new(G_LIST_MODEL(bm), NULL);
    gtk_drop_down_set_selected(GTK_DROP_DOWN(dd_b), (guint)(rm_band - 1));
    g_signal_connect(dd_b, "notify::selected", G_CALLBACK(on_rm_selector_changed), GINT_TO_POINTER(2));
    gtk_box_append(GTK_BOX(top), dd_b);

    GtkWidget *btn_read = gtk_button_new_with_label("Read Matrix ($0F)");
    GtkWidget *btn_save = gtk_button_new_with_label("Save Matrix ($0E)");
    g_signal_connect(btn_read, "clicked", G_CALLBACK(on_rm_read_clicked), NULL);
    g_signal_connect(btn_save, "clicked", G_CALLBACK(on_rm_save_clicked), NULL);
    gtk_box_append(GTK_BOX(top), btn_read);
    gtk_box_append(GTK_BOX(top), btn_save);

    GtkWidget *grid = gtk_grid_new();
    gtk_grid_set_row_spacing(GTK_GRID(grid), 4);
    gtk_grid_set_column_spacing(GTK_GRID(grid), 3);
    gtk_box_append(GTK_BOX(vbox), grid);

    gtk_grid_attach(GTK_GRID(grid), gtk_label_new("Slot/Opt"), 0, 0, 1, 1);
    for (int r = 0; r < MAX_RELAYS; r++) {
        char lbl[8];
        snprintf(lbl, sizeof(lbl), "R%d", r + 1);
        gtk_grid_attach(GTK_GRID(grid), gtk_label_new(lbl), r + 1, 0, 1, 1);
    }
    gtk_grid_attach(GTK_GRID(grid), gtk_label_new("Action"), MAX_RELAYS + 1, 0, 1, 1);

    for (int opt = 0; opt < MAX_OPTIONS; opt++) {
        char lbl[16];
        snprintf(lbl, sizeof(lbl), "Opt %d", opt + 1);
        gtk_grid_attach(GTK_GRID(grid), gtk_label_new(lbl), 0, opt + 1, 1, 1);
        for (int r = 0; r < MAX_RELAYS; r++) {
            char rlbl[8];
            snprintf(rlbl, sizeof(rlbl), "%d", r + 1);
            GtkWidget *tb = gtk_toggle_button_new_with_label(rlbl);
            relay_toggles[opt][r] = GTK_TOGGLE_BUTTON(tb);
            gtk_grid_attach(GTK_GRID(grid), tb, r + 1, opt + 1, 1, 1);
        }
        GtkWidget *btn_test = gtk_button_new_with_label("Test ($2C)");
        g_signal_connect(btn_test, "clicked", G_CALLBACK(on_rm_test_clicked), GINT_TO_POINTER(opt));
        gtk_grid_attach(GTK_GRID(grid), btn_test, MAX_RELAYS + 1, opt + 1, 1, 1);
    }

    sync_relay_widgets();
    on_rm_read_clicked(NULL, NULL);
    gtk_window_present(GTK_WINDOW(dlg_relays));
}

static void on_seg_read_clicked(GtkButton *btn, gpointer data) {
    (void)btn; (void)data;
    uint8_t zero = 0x00;
    send_shacklan_cmd(BASE_BM5 + app.bm5_unit, CMD_GET_FREQ_SEGMENTS, &zero, 1);
}

static void on_seg_save_clicked(GtkButton *btn, gpointer data) {
    (void)btn; (void)data;
    uint8_t addr = BASE_BM5 + app.bm5_unit;
    for (int s = 1; s <= MAX_SEGMENTS; s++) {
        uint16_t lo = (uint16_t)atoi(gtk_editable_get_text(GTK_EDITABLE(seg_lo_entries[s])));
        uint16_t hi = (uint16_t)atoi(gtk_editable_get_text(GTK_EDITABLE(seg_hi_entries[s])));
        app.seg_lower[s] = lo;
        app.seg_upper[s] = hi;
        uint8_t payload[5] = {
            (uint8_t)s,
            (uint8_t)(lo >> 8), (uint8_t)(lo & 0xFF),
            (uint8_t)(hi >> 8), (uint8_t)(hi & 0xFF)
        };
        send_shacklan_cmd(addr, CMD_SET_FREQ_SEGMENT, payload, sizeof(payload));
    }
}

static void on_seg_destroy(GtkWidget *w, gpointer data) {
    (void)w; (void)data;
    dlg_segments = NULL;
}

void show_segments_dialog(GtkWindow *parent) {
    if (dlg_segments) {
        gtk_window_present(GTK_WINDOW(dlg_segments));
        return;
    }

    dlg_segments = gtk_window_new();
    gtk_window_set_title(GTK_WINDOW(dlg_segments), "Frequency Segment Limits ($22 Read / $23 Save)");
    gtk_window_set_transient_for(GTK_WINDOW(dlg_segments), parent);
    gtk_window_set_default_size(GTK_WINDOW(dlg_segments), 440, 380);
    g_signal_connect(dlg_segments, "destroy", G_CALLBACK(on_seg_destroy), NULL);

    GtkWidget *vbox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
    gtk_widget_set_margin_start(vbox, 12);
    gtk_widget_set_margin_end(vbox, 12);
    gtk_widget_set_margin_top(vbox, 12);
    gtk_widget_set_margin_bottom(vbox, 12);
    gtk_window_set_child(GTK_WINDOW(dlg_segments), vbox);

    GtkWidget *grid = gtk_grid_new();
    gtk_grid_set_row_spacing(GTK_GRID(grid), 6);
    gtk_grid_set_column_spacing(GTK_GRID(grid), 8);
    gtk_box_append(GTK_BOX(vbox), grid);

    gtk_grid_attach(GTK_GRID(grid), gtk_label_new("Segment"), 0, 0, 1, 1);
    gtk_grid_attach(GTK_GRID(grid), gtk_label_new("Lower (kHz)"), 1, 0, 1, 1);
    gtk_grid_attach(GTK_GRID(grid), gtk_label_new("Upper (kHz)"), 2, 0, 1, 1);

    for (int s = 1; s <= MAX_SEGMENTS; s++) {
        char lbl[24];
        snprintf(lbl, sizeof(lbl), "Segment %d", s);
        gtk_grid_attach(GTK_GRID(grid), gtk_label_new(lbl), 0, s, 1, 1);
        seg_lo_entries[s] = GTK_ENTRY(gtk_entry_new());
        seg_hi_entries[s] = GTK_ENTRY(gtk_entry_new());
        gtk_grid_attach(GTK_GRID(grid), GTK_WIDGET(seg_lo_entries[s]), 1, s, 1, 1);
        gtk_grid_attach(GTK_GRID(grid), GTK_WIDGET(seg_hi_entries[s]), 2, s, 1, 1);
    }

    GtkWidget *btn_row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    gtk_box_append(GTK_BOX(vbox), btn_row);

    GtkWidget *btn_read = gtk_button_new_with_label("Read Segments ($22)");
    GtkWidget *btn_save = gtk_button_new_with_label("Save Segments ($23)");
    gtk_widget_set_hexpand(btn_read, TRUE);
    gtk_widget_set_hexpand(btn_save, TRUE);
    g_signal_connect(btn_read, "clicked", G_CALLBACK(on_seg_read_clicked), NULL);
    g_signal_connect(btn_save, "clicked", G_CALLBACK(on_seg_save_clicked), NULL);
    gtk_box_append(GTK_BOX(btn_row), btn_read);
    gtk_box_append(GTK_BOX(btn_row), btn_save);

    sync_segment_widgets();
    on_seg_read_clicked(NULL, NULL);
    gtk_window_present(GTK_WINDOW(dlg_segments));
}
