#include <Arduino.h>
#include <WiFi.h>

#if __has_include("secrets.h")
#include "secrets.h"
#else
#include "secrets.example.h"
#warning "Using include/secrets.example.h. Copy it to include/secrets.h and edit credentials."
#endif

#include "SrunClient.h"

#ifndef SRUN_FORCE_LOGIN_ON_BOOT
#define SRUN_FORCE_LOGIN_ON_BOOT 1
#endif

#ifndef SRUN_LOGOUT_OTHER_USER_ON_BOOT
#define SRUN_LOGOUT_OTHER_USER_ON_BOOT 1
#endif

SrunClient srun(SRUN_SERVER,
                SRUN_AC_ID,
                SRUN_N,
                SRUN_TYPE,
                SRUN_ENC,
                SRUN_MD5_EMPTY_PASSWORD != 0,
                HTTP_TIMEOUT_MS);

unsigned long lastCheckMs = 0;
bool hasCheckedOnce = false;

void connectRouterWifi() {
  if (WiFi.status() == WL_CONNECTED) {
    return;
  }

  Serial.printf("[wifi] Connecting to router WiFi: %s\n", ROUTER_WIFI_SSID);

  WiFi.mode(WIFI_STA);
  WiFi.persistent(false);
  WiFi.setAutoReconnect(true);
  WiFi.begin(ROUTER_WIFI_SSID, ROUTER_WIFI_PASSWORD);

  unsigned long start = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - start < WIFI_CONNECT_TIMEOUT_MS) {
    delay(500);
    Serial.print(".");
  }
  Serial.println();

  if (WiFi.status() == WL_CONNECTED) {
    Serial.printf("[wifi] Connected. ESP32 LAN IP: %s\n", WiFi.localIP().toString().c_str());
    Serial.printf("[wifi] Gateway: %s\n", WiFi.gatewayIP().toString().c_str());
  } else {
    Serial.println("[wifi] Connect timeout");
  }
}

void loginConfiguredAccount(const char* reason) {
  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("[wifi] Router WiFi disconnected");
    connectRouterWifi();
  }

  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("[srun] Skip login because router WiFi is not connected");
    return;
  }

  Serial.printf("[srun] %s: logging in configured account: %s\n", reason, SRUN_USERNAME);
  SrunLoginResult result = srun.login(SRUN_USERNAME, SRUN_PASSWORD);

  if (result.ok) {
    Serial.printf("[srun] Login OK. Portal IP: %s, online user: %s, message: %s\n",
                  result.ip.c_str(),
                  result.onlineUsername.length() > 0 ? result.onlineUsername.c_str() : "(unknown)",
                  result.message.c_str());
  } else {
    Serial.printf("[srun] Login failed. HTTP=%d, Portal IP=%s, online user: %s, message: %s\n",
                  result.httpCode,
                  result.ip.c_str(),
                  result.onlineUsername.length() > 0 ? result.onlineUsername.c_str() : "(unknown)",
                  result.message.c_str());
  }
}

void forceConfiguredAccountOnBoot() {
  if (WiFi.status() != WL_CONNECTED) {
    connectRouterWifi();
  }

  if (WiFi.status() != WL_CONNECTED) {
    return;
  }

#if SRUN_LOGOUT_OTHER_USER_ON_BOOT
  SrunOnlineInfo info = srun.onlineInfo();
  if (info.online && info.username.length() > 0 && info.username != SRUN_USERNAME) {
    Serial.printf("[srun] Boot found another online account: %s\n", info.username.c_str());
    Serial.println("[srun] Logging out current account before configured account login");
    String loggedOutUser;
    srun.logoutOnlineUser(&loggedOutUser);
    delay(1000);
  } else if (info.online && info.username.length() > 0) {
    Serial.printf("[srun] Boot online account is already configured account: %s\n", info.username.c_str());
    return;
  } else if (info.online) {
    Serial.println("[srun] Boot found an online session, username is unknown");
  }
#endif

  loginConfiguredAccount("Boot force login");
}

void ensureSrunOnline() {
  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("[wifi] Router WiFi disconnected");
    connectRouterWifi();
    return;
  }

  Serial.println("[srun] Checking online status");
  SrunOnlineInfo info = srun.onlineInfo();
  if (info.online) {
    if (info.username.length() > 0 && info.username != SRUN_USERNAME) {
      Serial.printf("[srun] Online with another account: %s\n", info.username.c_str());
      Serial.println("[srun] Logging out and switching to configured account");
      srun.logoutOnlineUser();
      delay(1000);
      loginConfiguredAccount("Account switch");
      return;
    }

    if (info.username.length() > 0) {
      Serial.printf("[srun] Already online as %s\n", info.username.c_str());
    } else {
      Serial.println("[srun] Already online");
    }
    return;
  }

  loginConfiguredAccount("Offline");
}

void setup() {
  Serial.begin(115200);
  delay(1000);

  Serial.println();
  Serial.println("[boot] ESP32 Srun auto login");

  connectRouterWifi();
#if SRUN_FORCE_LOGIN_ON_BOOT
  forceConfiguredAccountOnBoot();
#else
  ensureSrunOnline();
#endif
  lastCheckMs = millis();
  hasCheckedOnce = true;
}

void loop() {
  unsigned long now = millis();
  unsigned long intervalMs = static_cast<unsigned long>(SRUN_CHECK_INTERVAL_SEC) * 1000UL;

  if (!hasCheckedOnce || now - lastCheckMs >= intervalMs) {
    ensureSrunOnline();
    lastCheckMs = now;
    hasCheckedOnce = true;
  }

  delay(100);
}
