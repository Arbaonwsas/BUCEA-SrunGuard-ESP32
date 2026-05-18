#pragma once

// Copy this file to include/secrets.h and edit the values below.

#define ROUTER_WIFI_SSID "CHANGE_ME_ROUTER_WIFI"
#define ROUTER_WIFI_PASSWORD "CHANGE_ME_ROUTER_WIFI_PASSWORD"

#define SRUN_USERNAME "CHANGE_ME_CAMPUS_ACCOUNT"
#define SRUN_PASSWORD "CHANGE_ME_CAMPUS_PASSWORD"

#define SRUN_SERVER "10.1.1.131"
#define SRUN_AC_ID "1"
#define SRUN_N "200"
#define SRUN_TYPE "1"
#define SRUN_ENC "srun_bx1"

// BUCEA script currently uses HMAC-MD5("", token), not HMAC-MD5(password, token).
// Keep this as 1 to match the Python project in this folder.
#define SRUN_MD5_EMPTY_PASSWORD 1

#define SRUN_CHECK_INTERVAL_SEC 30
#define SRUN_FORCE_LOGIN_ON_BOOT 1
#define SRUN_LOGOUT_OTHER_USER_ON_BOOT 1
#define WIFI_CONNECT_TIMEOUT_MS 30000
#define HTTP_TIMEOUT_MS 6000
