#ifndef APP_CONFIG_H
#define APP_CONFIG_H

#define APP_WIFI_SSID "MICRO_ROS_AGENT"
#define APP_WIFI_PASSWORD "11221122"

#define APP_ZENOH_MODE "client"
/* Fixed Zenoh router locator. Keep this aligned with the host IP you want to use. */
#define APP_ZENOH_CONNECT "tcp/192.168.0.100:7447"

#define APP_COMMAND_KEYEXPR "gsoc/demo/joint_commands/batch"
#define APP_FEEDBACK_KEYEXPR "gsoc/demo/joint_feedback/echo"

#define APP_WIFI_TIMEOUT_SECONDS 30

#endif