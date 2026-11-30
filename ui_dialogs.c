#include "shacklan_cc.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>

#define SL_IDX_0 0

static GtkWidget   *dlg_band_table = NULL;
static GtkDropDown *simple_dd[SL_MAX_BANDS + 1];
static GtkDropDown *complex_dd[SL_MAX_OPTIONS];
static GtkEntry    *name_entries[SL_MAX_ANTENNAS];
static int          bt_radio = 1, bt_band = 5;

static GtkWidget       *dlg_relays = NULL;
static GtkDropDown     *rm_dd_target = NULL;
static GtkDropDown     *rm_dd_unit = NULL;
static GtkDropDown     *rm_dd_radio = NULL;
static GtkDropDown     *rm_dd_band = NULL;
static GtkLabel        *rm_row_labels[SL_MAX_ANTENNAS];
static GtkWidget       *rm_row_test_btns[SL_MAX_ANTENNAS];
static GtkToggleButton *relay_toggles[SL_MAX_ANTENNAS][SL_MAX_RELAYS];
static int              rm_target = 0; /* 0 = BM-5 (12 slots), 1 = RC-16 (8 options) */
static int              rm_radio = 1, rm_band = 5;

static GtkWidget *dlg_segments = NULL;
static GtkEntry  *seg_lo_entries[SL_MAX_SEGMENTS + 1];
static GtkEntry  *seg_hi_entries[SL_MAX_SEGMENTS + 1];

static GtkWidget *build_slot_dropdown(void) {
    char labels[SL_MAX_ANTENNAS + 1][SL_FW_LEN];
    const char *ptrs[SL_MAX_ANTENNAS + 2];

    snprintf(labels[SL_IDX_0], sizeof(labels[SL_IDX_0]), "0: None");
    ptrs[SL_IDX_0] = labels[SL_IDX_0];
    for (int s = 1; s <= SL_MAX_ANTENNAS; s++) {
        snprintf(labels[s], sizeof(labels[s]), "%d: %s", s, sl_state.ant_labels[s - 1]);
        ptrs[s] = labels[s];
    }
    ptrs[SL_MAX_ANTENNAS + 1] = NULL;
    return gtk_drop_down_new_from_strings(ptrs);
}

static void sync_band_table_widgets(void) {
    if (!dlg_band_table) return;
    for (int b = 1; b <= SL_MAX_BANDS; b++) {
        guint sel = sl_state.simple_table[b] <= SL_MAX_ANTENNAS ? sl_state.simple_table[b] : 0;
        gtk_drop_down_set_selected(simple_dd[b], sel);
    }
    for (int opt = 0; opt < SL_MAX_OPTIONS; opt++) {
        uint8_t v = sl_state.complex_table[bt_radio][bt_band][opt];
        gtk_drop_down_set_selected(complex_dd[opt], v <= SL_MAX_ANTENNAS ? v : 0);
    }
    for (int s = 0; s < SL_MAX_ANTENNAS; s++) {
        gtk_editable_set_text(GTK_EDITABLE(name_entries[s]), sl_state.ant_labels[s]);
    }
}

static void sync_relay_widgets(void) {
    if (!dlg_relays) return;
    bool is_bm5 = (rm_target == 0);
    int rows = is_bm5 ? SL_MAX_ANTENNAS : SL_MAX_OPTIONS;

    gtk_widget_set_visible(GTK_WIDGET(rm_dd_unit), !is_bm5);
    gtk_widget_set_visible(GTK_WIDGET(rm_dd_radio), !is_bm5);
    gtk_widget_set_visible(GTK_WIDGET(rm_dd_band), !is_bm5);

    for (int row = 0; row < SL_MAX_ANTENNAS; row++) {
        bool vis = (row < rows);
        gtk_widget_set_visible(GTK_WIDGET(rm_row_labels[row]), vis);
        gtk_widget_set_visible(rm_row_test_btns[row], vis);

        if (vis) {
            char lbl[SL_STR_LEN];
            if (is_bm5) {
                snprintf(lbl, sizeof(lbl), "Slot %d (%s)", row + 1, sl_state.ant_labels[row]);
            } else {
                snprintf(lbl, sizeof(lbl), "Opt %d", row + 1);
            }
            gtk_label_set_text(rm_row_labels[row], lbl);
        }

        uint16_t mask = 0;
        if (vis) {
            mask = is_bm5 ? sl_state.bm5_slot_relays[row + 1]
                          : sl_state.relay_matrix[rm_radio][rm_band][row];
        }

        for (int r = 0; r < SL_MAX_RELAYS; r++) {
            GtkWidget *tb = GTK_WIDGET(relay_toggles[row][r]);
            gtk_widget_set_visible(tb, vis);
            if (vis) {
                gtk_toggle_button_set_active(relay_toggles[row][r], (mask & (1U << r)) != 0);
            }
        }
    }
}

static void sync_segment_widgets(void) {
    if (!dlg_segments) return;
    for (int s = 1; s <= SL_MAX_SEGMENTS; s++) {
        char lo[SL_LABEL_LEN], hi[SL_LABEL_LEN];
        snprintf(lo, sizeof(lo), "%u", sl_state.seg_lower[s]);
        snprintf(hi, sizeof(hi), "%u", sl_state.seg_upper[s]);
        gtk_editable_set_text(GTK_EDITABLE(seg_lo_entries[s]), lo);
        gtk_editable_set_text(GTK_EDITABLE(seg_hi_entries[s]), hi);
    }
}

void dialogs_on_packet(uint8_t src, uint8_t cmd, const uint8_t *payload, size_t len) {
    (void)src;
    (void)payload;
    (void)len;
    switch (cmd) {
        case SL_MSG_SIMPLE_ANT_DATA:
        case SL_MSG_SIMPLE_ANT_UPDATED:
        case SL_MSG_COMPLEX_ANT_DATA:
        case SL_MSG_COMPLEX_ANT_UPD:
        case SL_MSG_ANTENNA_NAME:
        case SL_MSG_ANTENNA_NAME_UPD:
            sync_band_table_widgets();
            if (dlg_relays && rm_target == 0) sync_relay_widgets();
            break;
        case SL_MSG_RELAY_CONFIG:
        case SL_MSG_RELAY_CONFIG_UPD:
            sync_relay_widgets();
            break;
        case SL_MSG_SEGMENT_DATA:
        case SL_MSG_SEGMENT_DATA_UPD:
            sync_segment_widgets();
            break;
        default:
            break;
    }
}

/* =========================================================================
 * Band Table & Antenna Names Dialog
 * ========================================================================= */

static void on_bt_read_simple(GtkButton *btn, gpointer data) {
    (void)btn; (void)data;
    sl_read_simple_table();
}

static void on_bt_save_simple(GtkButton *btn, gpointer data) {
    (void)btn; (void)data;
    uint8_t table[SL_MAX_BANDS + 1] = {0};
    for (int b = 1; b <= SL_MAX_BANDS; b++) {
        table[b] = (uint8_t)gtk_drop_down_get_selected(simple_dd[b]);
    }
    sl_write_simple_table(table);
}

static void on_bt_rad_band_changed(GObject *obj, GParamSpec *pspec, gpointer data) {
    (void)pspec;
    int kind = GPOINTER_TO_INT(data);
    guint sel = gtk_drop_down_get_selected(GTK_DROP_DOWN(obj));
    if (kind == 1) bt_radio = (int)sel + 1;
    if (kind == 2) bt_band  = (int)sel + 1;
    sl_read_complex_table((uint8_t)bt_radio, (uint8_t)bt_band);
    sync_band_table_widgets();
}

static void on_bt_save_complex(GtkButton *btn, gpointer data) {
    (void)btn; (void)data;
    uint8_t opts[SL_MAX_OPTIONS];
    for (int opt = 0; opt < SL_MAX_OPTIONS; opt++) {
        opts[opt] = (uint8_t)gtk_drop_down_get_selected(complex_dd[opt]);
    }
    sl_write_complex_table((uint8_t)bt_radio, (uint8_t)bt_band, opts);
}

static void on_bt_save_names(GtkButton *btn, gpointer data) {
    (void)btn; (void)data;
    for (int s = 0; s < SL_MAX_ANTENNAS; s++) {
        const char *txt = gtk_editable_get_text(GTK_EDITABLE(name_entries[s]));
        snprintf(sl_state.ant_labels[s], sizeof(sl_state.ant_labels[s]), "%s", txt);
    }
    sl_write_antenna_names();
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

    for (int b = 1; b <= SL_MAX_BANDS; b++) {
        gtk_grid_attach(GTK_GRID(g_simp), gtk_label_new(SL_BAND_NAMES[b]), 0, b - 1, 1, 1);
        simple_dd[b] = GTK_DROP_DOWN(build_slot_dropdown());
        gtk_widget_set_hexpand(GTK_WIDGET(simple_dd[b]), TRUE);
        gtk_grid_attach(GTK_GRID(g_simp), GTK_WIDGET(simple_dd[b]), 1, b - 1, 1, 1);
    }
    GtkWidget *btn_r_simp = gtk_button_new_with_label("Read ($0A)");
    GtkWidget *btn_s_simp = gtk_button_new_with_label("Save ($09)");
    g_signal_connect(btn_r_simp, "clicked", G_CALLBACK(on_bt_read_simple), NULL);
    g_signal_connect(btn_s_simp, "clicked", G_CALLBACK(on_bt_save_simple), NULL);
    gtk_grid_attach(GTK_GRID(g_simp), btn_r_simp, 0, SL_MAX_BANDS, 1, 1);
    gtk_grid_attach(GTK_GRID(g_simp), btn_s_simp, 1, SL_MAX_BANDS, 1, 1);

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

    const char * const radios[] = { "Radio 1", "Radio 2", "Radio 3", "Radio 4", NULL };
    GtkWidget *dd_r = gtk_drop_down_new_from_strings(radios);
    gtk_drop_down_set_selected(GTK_DROP_DOWN(dd_r), (guint)(bt_radio - 1));
    g_signal_connect(dd_r, "notify::selected", G_CALLBACK(on_bt_rad_band_changed), GINT_TO_POINTER(1));
    gtk_grid_attach(GTK_GRID(g_comp), dd_r, 0, 0, 1, 1);

    const char *bands[SL_MAX_BANDS + 1];
    for (int b = 1; b <= SL_MAX_BANDS; b++) bands[b - 1] = SL_BAND_NAMES[b];
    bands[SL_MAX_BANDS] = NULL;
    GtkWidget *dd_b = gtk_drop_down_new_from_strings(bands);
    gtk_drop_down_set_selected(GTK_DROP_DOWN(dd_b), (guint)(bt_band - 1));
    g_signal_connect(dd_b, "notify::selected", G_CALLBACK(on_bt_rad_band_changed), GINT_TO_POINTER(2));
    gtk_grid_attach(GTK_GRID(g_comp), dd_b, 1, 0, 1, 1);
    for (int opt = 0; opt < SL_MAX_OPTIONS; opt++) {
      char lbl[SL_STR_LEN];
      snprintf(lbl, sizeof(lbl), "Choice %d", opt + 1);
      gtk_grid_attach(GTK_GRID(g_comp), gtk_label_new(lbl), 0, opt + 1, 1, 1);
      complex_dd[opt] = GTK_DROP_DOWN(build_slot_dropdown());
      gtk_widget_set_hexpand(GTK_WIDGET(complex_dd[opt]), TRUE);
      gtk_grid_attach(GTK_GRID(g_comp), GTK_WIDGET(complex_dd[opt]), 1, opt + 1, 1, 1);
    }
    GtkWidget *btn_s_comp = gtk_button_new_with_label("Save Complex ($0C)");
    g_signal_connect(btn_s_comp, "clicked", G_CALLBACK(on_bt_save_complex), NULL);
    gtk_grid_attach(GTK_GRID(g_comp), btn_s_comp, 0, SL_MAX_OPTIONS + 1, 2, 1);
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
    for (int s = 0; s < SL_MAX_ANTENNAS; s++) {
      char lbl[SL_STR_LEN];
      snprintf(lbl, sizeof(lbl), "Slot %02X", s + 1);
      gtk_grid_attach(GTK_GRID(g_names), gtk_label_new(lbl), 0, s, 1, 1);
      name_entries[s] = GTK_ENTRY(gtk_entry_new());
      gtk_entry_set_max_length(name_entries[s], 10);
      gtk_grid_attach(GTK_GRID(g_names), GTK_WIDGET(name_entries[s]), 1, s, 1, 1);
    }
    GtkWidget *btn_s_names = gtk_button_new_with_label("Save Names ($4E)");
    g_signal_connect(btn_s_names, "clicked", G_CALLBACK(on_bt_save_names), NULL);
    gtk_grid_attach(GTK_GRID(g_names), btn_s_names, 0, SL_MAX_ANTENNAS, 2, 1);
    sync_band_table_widgets();
    sl_read_simple_table();
    gtk_window_present(GTK_WINDOW(dlg_band_table));
}
/* =========================================================================
   • 16-Relay Matrix Editor (BM-5 Per-Slot & RC-16 Per-Radio/Band)
   • ========================================================================= */
static void on_rm_read_clicked(GtkButton *btn, gpointer data) {
  (void)btn; (void)data;
  if (rm_target == 0) {
    sl_read_bm5_relays();
  } else {
    sl_read_rc16_relays((uint8_t)rm_radio, (uint8_t)rm_band);
  }
}
static void on_rm_selector_changed(GObject *obj, GParamSpec *pspec, gpointer data) {
  (void)pspec;
  int kind = GPOINTER_TO_INT(data);
  guint sel = gtk_drop_down_get_selected(GTK_DROP_DOWN(obj));
  if (kind == 0) {
    rm_target = (int)sel;
  } else if (kind == 1) {
    rm_radio = (int)sel + 1;
  } else if (kind == 2) {
    rm_band = (int)sel + 1;
  } else if (kind == 3) {
    sl_state.rc16_unit = (uint8_t)(sel + 1);
    save_ini_settings();
  }
  sync_relay_widgets();
  on_rm_read_clicked(NULL, NULL);
}
static void on_rm_save_clicked(GtkButton *btn, gpointer data) {
  (void)btn; (void)data;
  if (rm_target == 0) {
    for (int s = 0; s < SL_MAX_ANTENNAS; s++) {
      uint16_t mask = 0;
      for (int r = 0; r < SL_MAX_RELAYS; r++) {
	if (gtk_toggle_button_get_active(relay_toggles[s][r])) {
	  mask |= (uint16_t)(1U << r);
	}
      }
      sl_state.bm5_slot_relays[s + 1] = mask;
    }
    sl_write_bm5_relays();
  } else {
    for (int opt = 0; opt < SL_MAX_OPTIONS; opt++) {
      uint16_t mask = 0;
      for (int r = 0; r < SL_MAX_RELAYS; r++) {
	if (gtk_toggle_button_get_active(relay_toggles[opt][r])) {
	  mask |= (uint16_t)(1U << r);
	}
      }
      sl_state.relay_matrix[rm_radio][rm_band][opt] = mask;
    }
    sl_write_rc16_relays((uint8_t)rm_radio, (uint8_t)rm_band);
  }
}
static void on_rm_test_clicked(GtkButton *btn, gpointer data) {
  (void)btn;
  int row = GPOINTER_TO_INT(data);
  uint16_t mask = 0;
  for (int r = 0; r < SL_MAX_RELAYS; r++) {
    if (gtk_toggle_button_get_active(relay_toggles[row][r])) {
      mask |= (uint16_t)(1U << r);
    }
  }
  sl_test_relays(rm_target == 0, mask);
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
  gtk_window_set_default_size(GTK_WINDOW(dlg_relays), 980, 520);
  g_signal_connect(dlg_relays, "destroy", G_CALLBACK(on_rm_destroy), NULL);
  GtkWidget *vbox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
  gtk_widget_set_margin_start(vbox, 10);
  gtk_widget_set_margin_end(vbox, 10);
  gtk_widget_set_margin_top(vbox, 10);
  gtk_widget_set_margin_bottom(vbox, 10);
  gtk_window_set_child(GTK_WINDOW(dlg_relays), vbox);
  GtkWidget *top = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
  gtk_box_append(GTK_BOX(vbox), top);
  const char * const targets[] = { "BM-5 (Per-Slot)", "RC-16 ($30 Driver)", NULL };
  rm_dd_target = GTK_DROP_DOWN(gtk_drop_down_new_from_strings(targets));
  gtk_drop_down_set_selected(rm_dd_target, (guint)rm_target);
  g_signal_connect(rm_dd_target, "notify::selected", G_CALLBACK(on_rm_selector_changed), GINT_TO_POINTER(0));
  gtk_box_append(GTK_BOX(top), GTK_WIDGET(rm_dd_target));
  const char * const rc_units[] = { "RC-16 #1", "RC-16 #2", "RC-16 #3", "RC-16 #4", "RC-16 #5 (RX)", NULL };
  rm_dd_unit = GTK_DROP_DOWN(gtk_drop_down_new_from_strings(rc_units));
  guint u_idx = (sl_state.rc16_unit >= 1 && sl_state.rc16_unit <= 5) ? (guint)(sl_state.rc16_unit - 1) : 0;
  gtk_drop_down_set_selected(rm_dd_unit, u_idx);
  g_signal_connect(rm_dd_unit, "notify::selected", G_CALLBACK(on_rm_selector_changed), GINT_TO_POINTER(3));
  gtk_box_append(GTK_BOX(top), GTK_WIDGET(rm_dd_unit));
  const char * const radios[] = { "Radio 1", "Radio 2", "Radio 3", "Radio 4", NULL };
  rm_dd_radio = GTK_DROP_DOWN(gtk_drop_down_new_from_strings(radios));
  gtk_drop_down_set_selected(rm_dd_radio, (guint)(rm_radio - 1));
  g_signal_connect(rm_dd_radio, "notify::selected", G_CALLBACK(on_rm_selector_changed), GINT_TO_POINTER(1));
  gtk_box_append(GTK_BOX(top), GTK_WIDGET(rm_dd_radio));
  const char *bands[SL_MAX_BANDS + 1];
  for (int b = 1; b <= SL_MAX_BANDS; b++) bands[b - 1] = SL_BAND_NAMES[b];
  bands[SL_MAX_BANDS] = NULL;
  rm_dd_band = GTK_DROP_DOWN(gtk_drop_down_new_from_strings(bands));
  gtk_drop_down_set_selected(rm_dd_band, (guint)(rm_band - 1));
  g_signal_connect(rm_dd_band, "notify::selected", G_CALLBACK(on_rm_selector_changed), GINT_TO_POINTER(2));
  gtk_box_append(GTK_BOX(top), GTK_WIDGET(rm_dd_band));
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
  gtk_grid_attach(GTK_GRID(grid), gtk_label_new("Slot / Option"), 0, 0, 1, 1);
  for (int r = 0; r < SL_MAX_RELAYS; r++) {
    char lbl[SL_LABEL_LEN];
    snprintf(lbl, sizeof(lbl), "R%d", r + 1);
    gtk_grid_attach(GTK_GRID(grid), gtk_label_new(lbl), r + 1, 0, 1, 1);
  }
  gtk_grid_attach(GTK_GRID(grid), gtk_label_new("Action"), SL_MAX_RELAYS + 1, 0, 1, 1);
  for (int row = 0; row < SL_MAX_ANTENNAS; row++) {
    char lbl[SL_STR_LEN];
    snprintf(lbl, sizeof(lbl), "Slot %d", row + 1);
    rm_row_labels[row] = GTK_LABEL(gtk_label_new(lbl));
    gtk_label_set_xalign(rm_row_labels[row], 0.0f);
    gtk_grid_attach(GTK_GRID(grid), GTK_WIDGET(rm_row_labels[row]), 0, row + 1, 1, 1);
    for (int r = 0; r < SL_MAX_RELAYS; r++) {
      char rlbl[SL_LABEL_LEN];
      snprintf(rlbl, sizeof(rlbl), "%d", r + 1);
      GtkWidget *tb = gtk_toggle_button_new_with_label(rlbl);
      relay_toggles[row][r] = GTK_TOGGLE_BUTTON(tb);
      gtk_grid_attach(GTK_GRID(grid), tb, r + 1, row + 1, 1, 1);
    }
    rm_row_test_btns[row] = gtk_button_new_with_label("Test ($2C)");
    g_signal_connect(rm_row_test_btns[row], "clicked", G_CALLBACK(on_rm_test_clicked), GINT_TO_POINTER(row));
    gtk_grid_attach(GTK_GRID(grid), rm_row_test_btns[row], SL_MAX_RELAYS + 1, row + 1, 1, 1);
  }
  sync_relay_widgets();
  on_rm_read_clicked(NULL, NULL);
  gtk_window_present(GTK_WINDOW(dlg_relays));
}
/* =========================================================================
   • Frequency Segment Limits Dialog ($22 Read / $23 Save)
   • ========================================================================= */
static bool parse_khz_entry(GtkEntry *entry, uint16_t *out) {
  const char *txt = gtk_editable_get_text(GTK_EDITABLE(entry));
  if (!txt || txt[SL_IDX_0] == '\0') {
    *out = 0;
    return true;
  }
  char *endptr = NULL;
  errno = 0;
  unsigned long val = strtoul(txt, &endptr, 10);
  if (errno != 0 || endptr == txt || *endptr != '\0' || val > 65535UL) {
    return false;
  }
  *out = (uint16_t)val;
  return true;
}
static void on_seg_read_clicked(GtkButton *btn, gpointer data) {
  (void)btn; (void)data;
  sl_read_segments();
}
static void on_seg_save_clicked(GtkButton *btn, gpointer data) {
  (void)btn; (void)data;
  for (int s = 1; s <= SL_MAX_SEGMENTS; s++) {
    uint16_t lo = 0, hi = 0;
    if (!parse_khz_entry(seg_lo_entries[s], &lo) || !parse_khz_entry(seg_hi_entries[s], &hi)) {
      log_msg("Invalid kHz range in Segment %d (must be 0..65535).", s);
      continue;
    }
    sl_write_segment((uint8_t)s, lo, hi);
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
  for (int s = 1; s <= SL_MAX_SEGMENTS; s++) {
    char lbl[SL_STR_LEN];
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
