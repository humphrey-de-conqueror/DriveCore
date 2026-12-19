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
#include <syslog.h>
#include <unistd.h>

#define CAN_ID_TELEMETRY 0x100
#define CAN_ID_DTC       0x200

typedef struct {
    int sock_fd;
    uint16_t rpm;
    uint8_t coolant_c;
    uint8_t speed_kmh;
    uint8_t throttle_pct;
    int interval_ms;
    pthread_mutex_t lock;
} ecu_state_t;

static volatile sig_atomic_t g_running = 1;

static void handle_signal(int sig) {
    (void)sig;
    g_running = 0;
}

static int open_can_socket(const char *ifname) {
    int fd = socket(PF_CAN, SOCK_RAW, CAN_RAW);
    if (fd < 0) {
        syslog(LOG_ERR, "socket(PF_CAN) failed: %s", strerror(errno));
        return -1;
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

static void sleep_ms(int ms) {
    struct timespec ts;
    ts.tv_sec = ms / 1000;
    ts.tv_nsec = (long)(ms % 1000) * 1000000L;
    nanosleep(&ts, NULL);
}

static void *telemetry_thread(void *arg) {
    ecu_state_t *st = (ecu_state_t *)arg;
    unsigned int tick = 0;

    while (g_running) {
        struct can_frame frame;
        memset(&frame, 0, sizeof(frame));
        frame.can_id = CAN_ID_TELEMETRY;
        frame.can_dlc = 5;

        pthread_mutex_lock(&st->lock);
        st->rpm = (uint16_t)(850 + ((tick * 120) % 4500));
        st->coolant_c = (uint8_t)(80 + ((tick / 3) % 30));
        st->speed_kmh = (uint8_t)((tick * 5) % 130);
        st->throttle_pct = (uint8_t)(10 + ((tick * 7) % 85));

        frame.data[0] = (uint8_t)((st->rpm >> 8) & 0xFF);
        frame.data[1] = (uint8_t)(st->rpm & 0xFF);
        frame.data[2] = (uint8_t)(st->coolant_c + 40);
        frame.data[3] = st->speed_kmh;
        frame.data[4] = st->throttle_pct;
        pthread_mutex_unlock(&st->lock);

        ssize_t nbytes = write(st->sock_fd, &frame, sizeof(frame));
        if (nbytes != (ssize_t)sizeof(frame)) {
            syslog(LOG_WARNING, "failed to write telemetry frame: %s", strerror(errno));
        }

        tick++;
        sleep_ms(st->interval_ms);
    }

    return NULL;
}

static void *fault_thread(void *arg) {
    ecu_state_t *st = (ecu_state_t *)arg;
    unsigned int cycle = 0;

    while (g_running) {
        /* Emit a simulated DTC frame every ~3 seconds */
        for (int i = 0; i < 30 && g_running; i++) {
            sleep_ms(100);
        }
        if (!g_running) break;

        struct can_frame frame;
        memset(&frame, 0, sizeof(frame));
        frame.can_id = CAN_ID_DTC;
        frame.can_dlc = 4;

        uint8_t severity = (cycle % 2 == 0) ? 1 : 2;      /* 1=Warning, 2=Critical */
        uint16_t code = (cycle % 2 == 0) ? 0x0115 : 0x0300;
        uint8_t subsystem = (cycle % 2 == 0) ? 0x02 : 0x01; /* 0x02=Cooling, 0x01=Engine */

        frame.data[0] = severity;
        frame.data[1] = (uint8_t)((code >> 8) & 0xFF);
        frame.data[2] = (uint8_t)(code & 0xFF);
        frame.data[3] = subsystem;

        pthread_mutex_lock(&st->lock);
        ssize_t nbytes = write(st->sock_fd, &frame, sizeof(frame));
        pthread_mutex_unlock(&st->lock);

        if (nbytes == (ssize_t)sizeof(frame)) {
            syslog(LOG_NOTICE, "DTC emitted: severity=%u code=0x%04X subsystem=0x%02X",
                   severity, code, subsystem);
        } else {
            syslog(LOG_WARNING, "failed to write DTC frame: %s", strerror(errno));
        }

        cycle++;
    }

    return NULL;
}

int main(int argc, char *argv[]) {
    const char *ifname = "vcan0";
    int interval_ms = 500;

    if (argc >= 2) ifname = argv[1];
    if (argc >= 3) {
        int val = atoi(argv[2]);
        if (val >= 50 && val <= 10000) interval_ms = val;
    }

    openlog("ecu-sim", LOG_PID | LOG_CONS, LOG_DAEMON);
    signal(SIGINT, handle_signal);
    signal(SIGTERM, handle_signal);

    int sock_fd = open_can_socket(ifname);
    if (sock_fd < 0) {
        closelog();
        return 1;
    }

    ecu_state_t state;
    memset(&state, 0, sizeof(state));
    state.sock_fd = sock_fd;
    state.interval_ms = interval_ms;
    pthread_mutex_init(&state.lock, NULL);

    syslog(LOG_INFO, "DriveCore ecu-sim started on %s (interval=%dms)", ifname, interval_ms);

    pthread_t t_telem, t_fault;
    if (pthread_create(&t_telem, NULL, telemetry_thread, &state) != 0 ||
        pthread_create(&t_fault, NULL, fault_thread, &state) != 0) {
        syslog(LOG_ERR, "failed to create worker threads");
        g_running = 0;
    } else {
        pthread_join(t_telem, NULL);
        pthread_join(t_fault, NULL);
    }

    pthread_mutex_destroy(&state.lock);
    close(sock_fd);
    syslog(LOG_INFO, "DriveCore ecu-sim stopped cleanly");
    closelog();
    return 0;
}
