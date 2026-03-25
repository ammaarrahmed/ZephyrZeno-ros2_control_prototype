#include <errno.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <zephyr/kernel.h>
#include <zephyr/net/net_if.h>
#include <zephyr/net/net_mgmt.h>
#include <zephyr/net/socket.h>
#include <zephyr/net/wifi_mgmt.h>
#include <zephyr/sys/printk.h>

#include <zenoh-pico.h>

#include "app_config.h"

static K_SEM_DEFINE(wifi_connected_sem, 0, 1);
static K_SEM_DEFINE(ip_ready_sem, 0, 1);

static struct net_mgmt_event_callback wifi_cb;
static struct net_mgmt_event_callback ipv4_cb;

static int probe_tcp_locator(const char *locator) {
    static const char prefix[] = "tcp/";
    struct sockaddr_in server_addr = {0};
    char host[64];
    const char *port_start;
    const char *host_start;
    size_t host_len;
    long port;
    int socket_fd;
    int ret;

    if (strncmp(locator, prefix, strlen(prefix)) != 0) {
        printk("TCP probe skipped: unsupported locator '%s'\n", locator);
        return -EINVAL;
    }

    host_start = locator + strlen(prefix);
    port_start = strrchr(host_start, ':');
    if (port_start == NULL) {
        printk("TCP probe failed: locator '%s' has no port\n", locator);
        return -EINVAL;
    }

    host_len = (size_t)(port_start - host_start);
    if (host_len == 0U || host_len >= sizeof(host)) {
        printk("TCP probe failed: invalid host in locator '%s'\n", locator);
        return -EINVAL;
    }

    memcpy(host, host_start, host_len);
    host[host_len] = '\0';

    port = strtol(port_start + 1, NULL, 10);
    if (port <= 0 || port > 65535) {
        printk("TCP probe failed: invalid port in locator '%s'\n", locator);
        return -EINVAL;
    }

    socket_fd = zsock_socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (socket_fd < 0) {
        printk("TCP probe failed: socket() errno=%d\n", errno);
        return -errno;
    }

    server_addr.sin_family = AF_INET;
    server_addr.sin_port = htons((uint16_t)port);
    if (zsock_inet_pton(AF_INET, host, &server_addr.sin_addr) != 1) {
        printk("TCP probe failed: inet_pton could not parse '%s'\n", host);
        zsock_close(socket_fd);
        return -EINVAL;
    }

    printk("TCP probe to %s:%ld...\n", host, port);
    ret = zsock_connect(socket_fd, (struct sockaddr *)&server_addr, sizeof(server_addr));
    if (ret < 0) {
        printk("TCP probe failed: connect() errno=%d\n", errno);
        zsock_close(socket_fd);
        return -errno;
    }

    printk("TCP probe succeeded\n");
    zsock_close(socket_fd);
    return 0;
}

static void wifi_event_handler(struct net_mgmt_event_callback *cb, uint32_t mgmt_event,
                               struct net_if *iface) {
    ARG_UNUSED(iface);

    if (mgmt_event == NET_EVENT_WIFI_CONNECT_RESULT) {
    const struct wifi_status *status = (const struct wifi_status *)cb->info;

        if (status != NULL && status->status == 0) {
            printk("Wi-Fi connected\n");
            k_sem_give(&wifi_connected_sem);
        } else {
            int code = status == NULL ? -1 : status->status;
            printk("Wi-Fi connect failed: %d\n", code);
        }
    }
}

static void ipv4_event_handler(struct net_mgmt_event_callback *cb, uint32_t mgmt_event,
                               struct net_if *iface) {
    ARG_UNUSED(cb);
    ARG_UNUSED(iface);

    if (mgmt_event == NET_EVENT_IPV4_DHCP_BOUND) {
        printk("DHCP address assigned\n");
        k_sem_give(&ip_ready_sem);
    }
}

static int connect_to_wifi(void) {
    struct wifi_connect_req_params params = {0};
    struct net_if *iface = net_if_get_wifi_sta();

    if (iface == NULL) {
        iface = net_if_get_default();
    }

    if (iface == NULL) {
        printk("No network interface available\n");
        return -ENODEV;
    }

    params.ssid = APP_WIFI_SSID;
    params.ssid_length = strlen(APP_WIFI_SSID);
    params.psk = APP_WIFI_PASSWORD;
    params.psk_length = strlen(APP_WIFI_PASSWORD);
    params.band = WIFI_FREQ_BAND_2_4_GHZ;
    params.channel = WIFI_CHANNEL_ANY;
    params.mfp = WIFI_MFP_OPTIONAL;
    params.security = params.psk_length > 0 ? WIFI_SECURITY_TYPE_PSK : WIFI_SECURITY_TYPE_NONE;

    printk("Connecting to Wi-Fi SSID '%s'...\n", APP_WIFI_SSID);
    int ret = net_mgmt(NET_REQUEST_WIFI_CONNECT, iface, &params, sizeof(params));
    if (ret != 0) {
        printk("NET_REQUEST_WIFI_CONNECT failed: %d\n", ret);
        return ret;
    }

    ret = k_sem_take(&wifi_connected_sem, K_SECONDS(APP_WIFI_TIMEOUT_SECONDS));
    if (ret != 0) {
        printk("Timed out waiting for Wi-Fi connection\n");
        return ret;
    }

    ret = k_sem_take(&ip_ready_sem, K_SECONDS(APP_WIFI_TIMEOUT_SECONDS));
    if (ret != 0) {
        printk("Timed out waiting for DHCP address\n");
        return ret;
    }

    return 0;
}

static void command_handler(z_loaned_sample_t *sample, void *context) {
    z_owned_publisher_t *feedback_pub = (z_owned_publisher_t *)context;
    z_view_string_t keystr;
    z_owned_string_t value;
    z_owned_bytes_t payload;

    z_keyexpr_as_view_string(z_sample_keyexpr(sample), &keystr);
    z_bytes_to_string(z_sample_payload(sample), &value);

    printk("Received Zenoh command on '%.*s'\n",
           (int)z_string_len(z_loan(keystr)),
           z_string_data(z_loan(keystr)));
    printk("Payload: %.*s\n",
           (int)z_string_len(z_loan(value)),
           z_string_data(z_loan(value)));

    z_bytes_clone(&payload, z_sample_payload(sample));
    if (z_publisher_put(z_loan(*feedback_pub), z_move(payload), NULL) < 0) {
        printk("Failed to echo payload back to host\n");
    } else {
        printk("Echoed payload back on '%s'\n", APP_FEEDBACK_KEYEXPR);
    }

    z_drop(z_move(value));
}

int main(void) {
    z_owned_config_t config;
    z_open_options_t open_options;
    z_result_t open_ret;
    z_owned_session_t session;
    z_owned_publisher_t feedback_pub;
    z_view_keyexpr_t command_key;
    z_view_keyexpr_t feedback_key;
    z_owned_closure_sample_t callback;

    printk("ESP32 Zephyr Zenoh prototype starting\n");

    net_mgmt_init_event_callback(&wifi_cb, wifi_event_handler, NET_EVENT_WIFI_CONNECT_RESULT);
    net_mgmt_add_event_callback(&wifi_cb);

    net_mgmt_init_event_callback(&ipv4_cb, ipv4_event_handler, NET_EVENT_IPV4_DHCP_BOUND);
    net_mgmt_add_event_callback(&ipv4_cb);

    k_sleep(K_SECONDS(3));

    if (connect_to_wifi() != 0) {
        printk("Stopping because Wi-Fi setup failed\n");
        return -1;
    }

    if (strlen(APP_ZENOH_CONNECT) == 0U) {
        printk("APP_ZENOH_CONNECT is empty. This firmware is configured for fixed-locator mode only.\n");
        return -1;
    }

    if (probe_tcp_locator(APP_ZENOH_CONNECT) != 0) {
        printk("Stopping because the ESP32 cannot establish a plain TCP connection to the host router address.\n");
        return -1;
    }

    z_config_default(&config);
    zp_config_insert(z_loan_mut(config), Z_CONFIG_MODE_KEY, APP_ZENOH_MODE);
    zp_config_insert(z_loan_mut(config), Z_CONFIG_CONNECT_KEY, APP_ZENOH_CONNECT);
    z_open_options_default(&open_options);
    open_options.auto_start_read_task = false;
    open_options.auto_start_lease_task = false;

    printk("Opening Zenoh session to %s...\n", APP_ZENOH_CONNECT);
    open_ret = z_open(&session, z_move(config), &open_options);
    if (open_ret < 0) {
        printk("Unable to open Zenoh session (z_open=%d)\n", open_ret);
        printk("Plain TCP reachability succeeded, so this failure is inside zenoh session setup rather than basic Wi-Fi routing.\n");
        return -1;
    }

    if (zp_start_read_task(z_loan_mut(session), NULL) < 0 ||
        zp_start_lease_task(z_loan_mut(session), NULL) < 0) {
        printk("Unable to start zenoh-pico read or lease task\n");
        z_drop(z_move(session));
        return -1;
    }

    z_view_keyexpr_from_str_unchecked(&feedback_key, APP_FEEDBACK_KEYEXPR);
    if (z_declare_publisher(z_loan(session), &feedback_pub, z_loan(feedback_key), NULL) < 0) {
        printk("Unable to declare feedback publisher\n");
        z_drop(z_move(session));
        return -1;
    }

    z_view_keyexpr_from_str_unchecked(&command_key, APP_COMMAND_KEYEXPR);
    z_closure(&callback, command_handler, NULL, &feedback_pub);
    if (z_declare_background_subscriber(z_loan(session), z_loan(command_key), z_move(callback), NULL) < 0) {
        printk("Unable to declare command subscriber\n");
        z_drop(z_move(feedback_pub));
        z_drop(z_move(session));
        return -1;
    }

    printk("Zenoh ready. Waiting for joint batches on '%s'\n", APP_COMMAND_KEYEXPR);
    while (true) {
        k_sleep(K_SECONDS(1));
    }

    return 0;
}