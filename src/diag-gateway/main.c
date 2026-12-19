#define _DEFAULT_SOURCE

#include <errno.h>
#include <linux/can.h>
#include <linux/can/raw.h>
#include <net/if.h>
#include <pthread.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <syslog.h>
#include <time.h>
#include <unistd.h>

#define CAN_ID_TELEMETRY 0x100
#define CAN_ID_DTC       0x200
#define DTC_LOG_PATH     "/var/log/drivecore-dtc.log"

typedef struct {
    uint16_t rpm;
    int coolant_c;
    uint8_t speed_kmh;
    uint8_t throttle_pct;
    unsigned long frames_rx;
    pthread_mutex_t lock;
} vehicle_state_t;

static volatile sig_atomic_t g_running = 1;

static void handle_signal(int sig) {
    (void)sig;
    g_running = 0;
}

static int open_filtered_can_socket(const char *ifname) {
    int fd = socket(PF_CAN, SOCK_RAW, CAN_RAW);
    if (fd < 0) {
        syslog(LOG_ERR, "socket(PF_CAN) failed: %s", strerror(errno));
        return -1;
    }

    struct can_filter filters[2];
    filters[0].can_id = CAN_ID_TELEMETRY;
    filters[0].can_mask = CAN_SFF_MASK;
    filters[1].can_id = CAN_ID_DTC;
    filters[1].can_mask = CAN_SFF_MASK;

    if (setsockopt(fd, SOL_CAN_RAW, CAN_RAW_FILTER, &filters, sizeof(filters)) < 0) {
        syslog(LOG_ERR, "setsockopt(CAN_RAW_FILTER) failed: %s", strerror(errno));
        close(fd);
        return -1;
    }

    struct timeval tv;
    tv.tv_sec = 0;
    tv.tv_usec = 500000; /* 500ms timeout so SIGTERM exits promptly */
    if (setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv)) < 0) {
        syslog(LOG_WARNING, "setsockopt(SO_RCVTIMEO) failed: %s", strerror(errno));
    }

    struct ifreq ifr;
    memset(&ifr, 0, sizeof(ifr));
    strncpy(ifr.ifr_name, ifname, IFNAMSIZ - 1);
    if (ioctl(fd, SIOCGIFINDEX, &ifr) < 0) {
        syslog(LOG_ERR, "ioctl(SIOCGIFINDEX, %s) failed: %s", ifname, strerror(errno));
        close(fd);
        return -1;
    }

    struct sockaddr_can addr;
    memset(&addr, 0, sizeof(addr));
    addr.can_family = AF_CAN;
    addr.can_ifindex = ifr.ifr_ifindex;

    if (bind(fd, (struct sockaddr *)&addr, sizeof(addr)) < 0) {
        syslog(LOG_ERR, "bind(%s) failed: %s", ifname, strerror(errno));
        close(fd);
        return -1;
    }

    return fd;
}

static const char *severity_str(uint8_t sev) {
    switch (sev) {
        case 0: return "CLEAR";
        case 1: return "WARNING";
        case 2: return "CRITICAL";
        default: return "UNKNOWN";
    }
}

static const char *subsystem_str(uint8_t sub) {
    switch (sub) {
        case 0x01: return "ENGINE";
        case 0x02: return "COOLING";
        case 0x03: return "SPEED";
        default: return "OTHER";
    }
}

static void log_dtc_event(const char *log_path, uint8_t severity, uint16_t code, uint8_t subsystem) {
    time_t now = time(NULL);
    struct tm tm_now;
    char ts[32];
    gmtime_r(&now, &tm_now);
    strftime(ts, sizeof(ts), "%Y-%m-%dT%H:%M:%SZ", &tm_now);

    FILE *fp = fopen(log_path, "a");
    if (!fp) {
        syslog(LOG_ERR, "failed to open DTC log %s: %s", log_path, strerror(errno));
        return;
    }

    fprintf(fp, "%s severity=%s code=P%04X subsystem=%s\n",
            ts, severity_str(severity), code, subsystem_str(subsystem));
    fflush(fp);
    fclose(fp);

    syslog(LOG_NOTICE, "DTC logged: severity=%s code=P%04X subsystem=%s",
           severity_str(severity), code, subsystem_str(subsystem));
}

int main(int argc, char *argv[]) {
    const char *ifname = "vcan0";
    const char *log_path = DTC_LOG_PATH;

    if (argc >= 2) ifname = argv[1];
    if (argc >= 3) log_path = argv[2];

    openlog("diag-gateway", LOG_PID | LOG_CONS, LOG_DAEMON);
    signal(SIGINT, handle_signal);
    signal(SIGTERM, handle_signal);

    int sock_fd = open_filtered_can_socket(ifname);
    if (sock_fd < 0) {
        closelog();
        return 1;
    }

    vehicle_state_t state;
    memset(&state, 0, sizeof(state));
    pthread_mutex_init(&state.lock, NULL);

    syslog(LOG_INFO, "DriveCore diag-gateway listening on %s (dtc_log=%s)", ifname, log_path);

    while (g_running) {
        struct can_frame frame;
        ssize_t nbytes = read(sock_fd, &frame, sizeof(frame));
        if (nbytes < 0) {
            if (errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR) {
                continue;
            }
            syslog(LOG_ERR, "read() failed: %s", strerror(errno));
            break;
        }
        if (nbytes != (ssize_t)sizeof(frame)) {
            continue;
        }

        if (frame.can_id == CAN_ID_TELEMETRY && frame.can_dlc >= 5) {
            uint16_t rpm = (uint16_t)(((uint16_t)frame.data[0] << 8) | frame.data[1]);
            int coolant_c = (int)frame.data[2] - 40;
            uint8_t speed_kmh = frame.data[3];
            uint8_t throttle_pct = frame.data[4];

            pthread_mutex_lock(&state.lock);
            state.rpm = rpm;
            state.coolant_c = coolant_c;
            state.speed_kmh = speed_kmh;
            state.throttle_pct = throttle_pct;
            state.frames_rx++;
            unsigned long count = state.frames_rx;
            pthread_mutex_unlock(&state.lock);

            if (count % 4 == 1) {
                syslog(LOG_INFO, "TEL rx=%lu rpm=%u coolant=%dC speed=%ukmh throttle=%u%%",
                       count, rpm, coolant_c, speed_kmh, throttle_pct);
            }
        } else if (frame.can_id == CAN_ID_DTC && frame.can_dlc >= 4) {
            uint8_t severity = frame.data[0];
            uint16_t code = (uint16_t)(((uint16_t)frame.data[1] << 8) | frame.data[2]);
            uint8_t subsystem = frame.data[3];
            log_dtc_event(log_path, severity, code, subsystem);
        }
    }

    pthread_mutex_destroy(&state.lock);
    close(sock_fd);
    syslog(LOG_INFO, "DriveCore diag-gateway stopped cleanly");
    closelog();
    return 0;
}
