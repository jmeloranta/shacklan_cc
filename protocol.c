#include "shacklan_cc.h"
#include <fcntl.h>
#include <termios.h>
#include <unistd.h>
#include <dirent.h>
#include <limits.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdarg.h>
#include <errno.h>

const char *BAND_NAMES[MAX_BANDS + 1] = {
    "None", "160m", "80m", "75m", "60m", "40m", "30m",
    "20m", "17m", "15m", "12m", "10m", "6m"
};

void set_serial_baud(int fd, bool legacy_9600) {
    if (fd < 0) return;
    struct termios tio;
    if (tcgetattr(fd, &tio) == 0) {
        speed_t spd = legacy_9600 ? B9600 : B57600;
        cfsetispeed(&tio, spd);
        cfsetospeed(&tio, spd);
        tcsetattr(fd, TCSANOW, &tio);
    }
}

static char *get_ini_path(void) {
    const char *cfg = g_get_user_config_dir();
    char *dir = g_build_filename(cfg, "shacklan_cc", NULL);
    g_mkdir_with_parents(dir, 0755);
    char *path = g_build_filename(dir, "shacklan_cc.ini", NULL);
    g_free(dir);
    return path;
}

void load_ini_settings(void) {
    char *path = get_ini_path();
    GKeyFile *kf = g_key_file_new();
    if (g_key_file_load_from_file(kf, path, G_KEY_FILE_NONE, NULL)) {
        char *port = g_key_file_get_string(kf, "Comm", "UsbPort", NULL);
        if (port) {
            snprintf(app.saved_port, sizeof(app.saved_port), "%s", port);
            g_free(port);
        }
        app.legacy_baud = g_key_file_get_boolean(kf, "Comm", "Legacy", NULL);
        app.macro_mode  = g_key_file_get_boolean(kf, "Main", "MacroMode", NULL);

        int unit = g_key_file_get_integer(kf, "Main", "BM5Unit", NULL);
        if (unit >= 1 && unit <= MAX_UNITS) app.bm5_unit = (uint8_t)unit;

        int u_pb2 = g_key_file_get_integer(kf, "Main", "PB2Unit", NULL);
        if (u_pb2 >= 1 && u_pb2 <= MAX_UNITS) app.pb2_unit = (uint8_t)u_pb2;

        int u_pb3 = g_key_file_get_integer(kf, "Main", "PB3Unit", NULL);
        if (u_pb3 >= 1 && u_pb3 <= MAX_UNITS) app.pb3_unit = (uint8_t)u_pb3;

        int u_sq4 = g_key_file_get_integer(kf, "Main", "SQ4Unit", NULL);
        if (u_sq4 >= 1 && u_sq4 <= MAX_UNITS) app.sq4_unit = (uint8_t)u_sq4;

        int u_sal = g_key_file_get_integer(kf, "Main", "SALUnit", NULL);
        if (u_sal >= 1 && u_sal <= MAX_UNITS) app.sal_unit = (uint8_t)u_sal;

        for (int i = 0; i < MAX_ANTENNAS; i++) {
            char key[32];
            snprintf(key, sizeof(key), "Ant_%d", i + 1);
            char *nm = g_key_file_get_string(kf, "Antennas", key, NULL);
            if (nm && nm[0] != '\0') {
                snprintf(app.ant_labels[i], sizeof(app.ant_labels[i]), "%s", nm);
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
    g_key_file_set_string(kf, "Comm", "UsbPort", app.saved_port);
    g_key_file_set_boolean(kf, "Comm", "Legacy", app.legacy_baud);
    g_key_file_set_boolean(kf, "Main", "MacroMode", app.macro_mode);
    g_key_file_set_integer(kf, "Main", "BM5Unit", app.bm5_unit);
    g_key_file_set_integer(kf, "Main", "PB2Unit", app.pb2_unit);
    g_key_file_set_integer(kf, "Main", "PB3Unit", app.pb3_unit);
    g_key_file_set_integer(kf, "Main", "SQ4Unit", app.sq4_unit);
    g_key_file_set_integer(kf, "Main", "SALUnit", app.sal_unit);

    for (int i = 0; i < MAX_ANTENNAS; i++) {
        char key[32];
        snprintf(key, sizeof(key), "Ant_%d", i + 1);
        g_key_file_set_string(kf, "Antennas", key, app.ant_labels[i]);
    }
    g_key_file_save_to_file(kf, path, NULL);
    g_key_file_free(kf);
    g_free(path);
}

void log_msg(const char *fmt, ...) {
    if (!app.log_buf) return;
    char buf[512];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);

    GtkTextIter end;
    gtk_text_buffer_get_end_iter(app.log_buf, &end);
    gtk_text_buffer_insert(app.log_buf, &end, buf, -1);
    gtk_text_buffer_insert(app.log_buf, &end, "\n", 1);

    int lines = gtk_text_buffer_get_line_count(app.log_buf);
    if (lines > 150) {
        GtkTextIter start, trim;
        gtk_text_buffer_get_start_iter(app.log_buf, &start);
        gtk_text_buffer_get_iter_at_line(app.log_buf, &trim, lines - 150);
        gtk_text_buffer_delete(app.log_buf, &start, &trim);
    }
    if (app.log_view) {
        gtk_text_buffer_get_end_iter(app.log_buf, &end);
        gtk_text_view_scroll_to_iter(GTK_TEXT_VIEW(app.log_view), &end, 0.0, FALSE, 0.0, 0.0);
    }
}

void send_raw_frame(const char *frame) {
    if (app.fd < 0) return;
    size_t len = strlen(frame);
    ssize_t wr = write(app.fd, frame, len);
    (void)wr;
}

void send_shacklan_cmd(uint8_t dest, uint8_t cmd, const uint8_t *data, size_t len) {
    char pkt[256];
    int pos = snprintf(pkt, sizeof(pkt), "[R%02XT%02XH", dest, cmd);
    for (size_t i = 0; i < len && pos < (int)sizeof(pkt) - 4; i++) {
        pos += snprintf(pkt + pos, sizeof(pkt) - pos, "%02X", data[i]);
    }
    pkt[pos++] = ']';
    pkt[pos++] = '\r';
    pkt[pos] = '\0';
    send_raw_frame(pkt);
}

static uint8_t mask_to_slot(uint16_t mask) {
    for (uint8_t i = 0; i < MAX_ANTENNAS; i++) {
        if (mask & (1U << i)) return i + 1;
    }
    return 0;
}

void send_radio_state_commands(void) {
    if (app.fd < 0) return;

    if (app.macro_mode) {
        uint8_t p12[10] = {
            (uint8_t)app.radios[1].band, (uint8_t)(app.radios[1].ant_mask & 0xFF),
            (uint8_t)app.radios[2].band, (uint8_t)(app.radios[2].ant_mask & 0xFF),
            (uint8_t)(app.radios[1].rx_mask & 0xFF), (uint8_t)(app.radios[2].rx_mask & 0xFF),
            0x00, 0x00, 0x00, 0x00
        };
        send_shacklan_cmd(ADDR_BROADCAST, CMD_DUAL_RADIO_12, p12, sizeof(p12));

        uint8_t p34[10] = {
            (uint8_t)app.radios[3].band, (uint8_t)(app.radios[3].ant_mask & 0xFF),
            (uint8_t)app.radios[4].band, (uint8_t)(app.radios[4].ant_mask & 0xFF),
            (uint8_t)(app.radios[3].rx_mask & 0xFF), (uint8_t)(app.radios[4].rx_mask & 0xFF),
            0x00, 0x00, 0x00, 0x00
        };
        send_shacklan_cmd(ADDR_BROADCAST, CMD_DUAL_RADIO_34, p34, sizeof(p34));
    } else {
        int r = app.current_radio;
        uint8_t slot = mask_to_slot(app.radios[r].ant_mask);
        if (slot > 0) {
            uint8_t payload[2] = { (uint8_t)r, slot };
            send_shacklan_cmd(BASE_BM5 + app.bm5_unit, CMD_RADIO_ANTENNA, payload, 2);
        }
    }
}

static void parse_shacklan_packet(const char *line) {
    if (strcmp(line, "[LINKOK]") == 0) {
        bool was_disconnected = (app.link_timeout_ticks == 0);
        app.link_timeout_ticks = 60;
        gtk_label_set_text(GTK_LABEL(app.lbl_link), "LINK OK");
        gtk_widget_add_css_class(app.lbl_link, "status-ok");
        if (was_disconnected) {
            uint8_t zero = 0x00;
            uint8_t bm5_addr = BASE_BM5 + app.bm5_unit;
            send_shacklan_cmd(bm5_addr, CMD_GET_VERSION, NULL, 0);
            send_shacklan_cmd(bm5_addr, CMD_GET_ANTENNA_NAME, &zero, 1);
            send_shacklan_cmd(bm5_addr, CMD_GET_SIMPLE_ANT, NULL, 0);
        }
        return;
    }

    size_t slen = strlen(line);
    if (slen < 14 || line[0] != '[' || line[1] != 'T' || line[4] != 'R' || line[9] != 'H' || line[12] != 'M') {
        return;
    }

    unsigned int cmd = 0, dest = 0, src = 0, chan = 0;
    if (sscanf(line + 2, "%02X", &cmd) != 1) return;
    if (sscanf(line + 5, "%02X", &dest) != 1) return;
    if (sscanf(line + 7, "%02X", &src) != 1) return;
    if (sscanf(line + 10, "%02X", &chan) != 1) return;

    uint8_t payload[64];
    size_t plen = 0;
    for (size_t i = 13; i + 1 < slen && line[i] != ']' && plen < sizeof(payload); i += 2) {
        unsigned int b = 0;
        if (sscanf(line + i, "%02X", &b) != 1) break;
        payload[plen++] = (uint8_t)b;
    }

    uint8_t unit = (uint8_t)(src & 0x07);

    switch (cmd) {
        case CMD_RADIO_BAND_ANT: /* $13 */
            if (plen >= 4) {
                uint8_t r = payload[0];
                uint8_t b = payload[1];
                uint16_t freq = (plen >= 6) ? (uint16_t)((payload[4] << 8) | payload[5]) : 0;
                if (r >= 1 && r <= MAX_RADIOS && b >= 1 && b <= MAX_BANDS) {
                    app.radios[r].radio_band = b;
                    app.radios[r].freq_khz = freq;
                    if (app.radios[r].auto_mode) {
                        app.radios[r].band = b;
                        if (app.radios[r].last_mask[b] != 0) {
                            app.radios[r].ant_mask = app.radios[r].last_mask[b];
                        }
                    }
                    refresh_ui();
                }
            }
            break;

        case MSG_BM5_STATUS: /* $C4 */
            if (plen >= 10 && (unit == 0 || unit == app.bm5_unit)) {
                uint8_t slot = payload[0];
                uint8_t rad  = payload[1] & 0x0F;
                if (rad < 1 || rad > MAX_RADIOS) rad = 1;
                app.relay_mask = ((uint16_t)payload[8] << 8) | payload[9];
                if (slot >= 1 && slot <= MAX_ANTENNAS) {
                    app.radios[rad].ant_mask = (uint16_t)(1U << (slot - 1));
                }
                if (payload[2] >= 1 && payload[2] <= MAX_BANDS) {
                    app.radios[rad].band = payload[2];
                }
                if (payload[3] != 0xEE) {
                    app.radios[rad].freq_khz = (uint16_t)((payload[3] << 8) | payload[4]);
                }
                refresh_ui();
            }
            break;

        case MSG_RELAY_STATUS: /* $C1 */
            if (plen >= 2) {
                app.relay_mask = ((uint16_t)payload[0] << 8) | payload[1];
                refresh_ui();
            }
            break;

        case MSG_STACK_MATCH: /* $45 */
            if (plen >= 1 && unit >= 1 && unit <= MAX_UNITS) {
                if ((src & 0xF8) == BASE_STACK_MATCH) {
                    app.pb3_status[unit] = payload[0];
                } else {
                    app.pb2_status[unit] = payload[0];
                }
                refresh_ui();
            }
            break;

        case MSG_FOUR_SQUARE: /* $41 */
            if (plen >= 1 && unit >= 1 && unit <= MAX_UNITS) {
                app.sq4_status[unit] = payload[0];
                refresh_ui();
            }
            break;

        case MSG_SHARED_APEX: /* $4B */
            if (plen >= 2 && unit >= 1 && unit <= MAX_UNITS) {
                app.sal_mode[unit] = payload[0];
                app.sal_heading[unit] = payload[1];
                refresh_ui();
            }
            break;

        case MSG_VERSION: /* $CB */
            if (plen > 0) {
                size_t clen = plen < sizeof(app.fw_version) - 1 ? plen : sizeof(app.fw_version) - 1;
                memcpy(app.fw_version, payload, clen);
                app.fw_version[clen] = '\0';
                log_msg("BM-5 Firmware: %s", app.fw_version);
                refresh_ui();
            }
            break;

        case MSG_ANTENNA_NAME: /* $D1 */
            if (plen >= 11) {
                uint8_t slot = payload[0];
                if (slot >= 1 && slot <= MAX_ANTENNAS) {
                    char nm[11];
                    memcpy(nm, &payload[1], 10);
                    nm[10] = '\0';
                    for (int k = 9; k >= 0 && nm[k] == ' '; k--) nm[k] = '\0';
                    if (nm[0] != '\0') {
                        snprintf(app.ant_labels[slot - 1], sizeof(app.ant_labels[slot - 1]), "%s", nm);
                    }
                    refresh_ui();
                }
            }
            break;

        case MSG_SIMPLE_ANT_DATA:    /* $A2 */
        case MSG_SIMPLE_ANT_UPDATED: /* $A3 */
            if (plen >= 12) {
                size_t offset = (plen >= 13 && payload[0] == 0x00) ? 1 : 0;
                for (int b = 1; b <= MAX_BANDS; b++) {
                    app.simple_table[b] = payload[offset + b - 1];
                }
                log_msg("Simple 12-band table %s.", cmd == MSG_SIMPLE_ANT_UPDATED ? "updated" : "loaded");
            }
            break;

        case MSG_COMPLEX_ANT_DATA:    /* $A4 */
        case MSG_COMPLEX_ANT_UPDATED: /* $A5 */
            if (plen >= 10) {
                uint8_t r = payload[0], b = payload[1];
                if (r >= 1 && r <= MAX_RADIOS && b >= 1 && b <= MAX_BANDS) {
                    for (int opt = 0; opt < MAX_OPTIONS; opt++) {
                        app.complex_table[r][b][opt] = payload[2 + opt];
                    }
                    log_msg("Complex table R%u Band %s %s.", r, BAND_NAMES[b],
                            cmd == MSG_COMPLEX_ANT_UPDATED ? "updated" : "loaded");
                }
            }
            break;

        case MSG_RELAY_CONFIG:     /* $A6 */
        case MSG_RELAY_CONFIG_UPD: /* $A7 */
            if (plen >= 18) {
                uint8_t r = payload[0], b = payload[1];
                if (r >= 1 && r <= MAX_RADIOS && b >= 1 && b <= MAX_BANDS) {
                    for (int opt = 0; opt < MAX_OPTIONS; opt++) {
                        uint16_t mask = ((uint16_t)payload[2 + opt * 2] << 8) | payload[3 + opt * 2];
                        app.relay_matrix[r][b][opt] = mask;
                    }
                    log_msg("Relay matrix R%u Band %s %s.", r, BAND_NAMES[b],
                            cmd == MSG_RELAY_CONFIG_UPD ? "updated" : "loaded");
                }
            }
            break;

        case MSG_SEGMENT_DATA:     /* $B0 */
        case MSG_SEGMENT_DATA_UPD: /* $B1 */
            if (plen >= 5) {
                uint8_t seg = payload[0];
                if (seg >= 1 && seg <= MAX_SEGMENTS) {
                    app.seg_lower[seg] = ((uint16_t)payload[1] << 8) | payload[2];
                    app.seg_upper[seg] = ((uint16_t)payload[3] << 8) | payload[4];
                    log_msg("Segment %u: %u - %u kHz", seg, app.seg_lower[seg], app.seg_upper[seg]);
                }
            }
            break;

        default:
            log_msg("RX %s", line);
            break;
    }

    dialogs_on_packet((uint8_t)cmd, payload, plen);
}

gboolean on_serial_io(GIOChannel *source, GIOCondition cond, gpointer data) {
    (void)source;
    (void)data;
    if (cond & (G_IO_HUP | G_IO_ERR)) {
        log_msg("Serial port disconnected.");
        close(app.fd);
        app.fd = -1;
        gtk_button_set_label(GTK_BUTTON(app.btn_connect), "Connect");
        gtk_label_set_text(GTK_LABEL(app.lbl_link), "DISCONNECTED");
        gtk_widget_remove_css_class(app.lbl_link, "status-ok");
        return FALSE;
    }

    char buf[256];
    ssize_t n = read(app.fd, buf, sizeof(buf));
    if (n <= 0) return TRUE;

    for (ssize_t i = 0; i < n; i++) {
        char c = buf[i];
        if (c == '\r' || c == '\n') {
            if (app.rx_len > 0) {
                app.rx_line[app.rx_len] = '\0';
                parse_shacklan_packet(app.rx_line);
                app.rx_len = 0;
            }
        } else if (c >= 32 && c <= 126 && app.rx_len < sizeof(app.rx_line) - 1) {
            app.rx_line[app.rx_len++] = c;
        }
    }
    return TRUE;
}

void scan_serial_ports(void) {
    /* Strip any stray whitespace/newlines from saved_port */
    size_t slen = strlen(app.saved_port);
    while (slen > 0 && (app.saved_port[slen - 1] == '\n' ||
                        app.saved_port[slen - 1] == '\r' ||
                        app.saved_port[slen - 1] == ' ')) {
        app.saved_port[--slen] = '\0';
    }

    GtkStringList *new_model = gtk_string_list_new(NULL);
    guint select_idx = 0, idx = 0;
    bool found = false;
    char seen_targets[32][PATH_MAX];
    size_t seen_count = 0;

    DIR *by_id = opendir("/dev/serial/by-id");
    if (by_id) {
        struct dirent *ent;
        while ((ent = readdir(by_id)) != NULL) {
            if (ent->d_name[0] == '.') continue;
            char link_path[PATH_MAX + 32];
            char resolved[PATH_MAX];
            snprintf(link_path, sizeof(link_path), "/dev/serial/by-id/%s", ent->d_name);
            if (realpath(link_path, resolved) != NULL) {
                if (seen_count < 32) {
                    snprintf(seen_targets[seen_count++], PATH_MAX, "%s", resolved);
                }
                char entry[PATH_MAX * 2 + 16];
                snprintf(entry, sizeof(entry), "%s (%s)", ent->d_name, resolved);
                gtk_string_list_append(new_model, entry);

                size_t id_len = strlen(ent->d_name);
                if (!found && app.saved_port[0] != '\0' &&
                    (strcmp(entry, app.saved_port) == 0 ||
                     strcmp(link_path, app.saved_port) == 0 ||
                     strcmp(resolved, app.saved_port) == 0 ||
                     (strncmp(app.saved_port, ent->d_name, id_len) == 0 &&
                      (app.saved_port[id_len] == '\0' || app.saved_port[id_len] == ' ')))) {
                    select_idx = idx;
                    found = true;
                }
                idx++;
            }
        }
        closedir(by_id);
    }

    DIR *d = opendir("/dev");
    if (d) {
        struct dirent *ent;
        while ((ent = readdir(d)) != NULL) {
            if (strncmp(ent->d_name, "ttyUSB", 6) == 0 ||
                strncmp(ent->d_name, "ttyACM", 6) == 0 ||
                strncmp(ent->d_name, "ttyAMA", 6) == 0 ||
                strncmp(ent->d_name, "ttyS", 4) == 0) {
                char path[PATH_MAX + 16];
                snprintf(path, sizeof(path), "/dev/%s", ent->d_name);
                bool already = false;
                for (size_t k = 0; k < seen_count; k++) {
                    if (strcmp(seen_targets[k], path) == 0) {
                        already = true;
                        break;
                    }
                }
                if (!already) {
                    gtk_string_list_append(new_model, path);
                    if (!found && app.saved_port[0] != '\0' &&
                        strcmp(path, app.saved_port) == 0) {
                        select_idx = idx;
                        found = true;
                    }
                    idx++;
                }
            }
        }
        closedir(d);
    }

    if (g_list_model_get_n_items(G_LIST_MODEL(new_model)) == 0) {
        gtk_string_list_append(new_model, "/dev/ttyUSB0");
    }

    app.port_model = new_model;

    if (app.port_dropdown) {
        gtk_drop_down_set_model(GTK_DROP_DOWN(app.port_dropdown), G_LIST_MODEL(app.port_model));
        gtk_drop_down_set_selected(GTK_DROP_DOWN(app.port_dropdown), select_idx);
    }
    g_object_unref(new_model);
}

int open_serial_port(const char *selection, bool legacy_9600) {
    char dev_path[PATH_MAX + 32];
    if (selection[0] == '/') {
        snprintf(dev_path, sizeof(dev_path), "%s", selection);
    } else {
        char id_name[PATH_MAX];
        snprintf(id_name, sizeof(id_name), "%s", selection);
        char *paren = strstr(id_name, " (/dev/");
        if (paren) *paren = '\0';
        snprintf(dev_path, sizeof(dev_path), "/dev/serial/by-id/%s", id_name);
    }

    int fd = open(dev_path, O_RDWR | O_NOCTTY | O_NONBLOCK);
    if (fd < 0) return -1;

    struct termios tio;
    memset(&tio, 0, sizeof(tio));
    tcgetattr(fd, &tio);
    cfmakeraw(&tio);
    speed_t spd = legacy_9600 ? B9600 : B57600;
    cfsetispeed(&tio, spd);
    cfsetospeed(&tio, spd);
    tio.c_cflag |= (CLOCAL | CREAD | CS8);
    tio.c_cflag &= ~(PARENB | CSTOPB | CRTSCTS);
    tcsetattr(fd, TCSANOW, &tio);
    return fd;
}
