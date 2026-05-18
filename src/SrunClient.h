#pragma once

#include <Arduino.h>

struct SrunLoginResult {
  bool ok = false;
  int httpCode = 0;
  String message;
  String ip;
  String onlineUsername;
};

struct SrunOnlineInfo {
  bool online = false;
  int httpCode = 0;
  String username;
  String ip;
  uint32_t serverTime = 0;
};

class SrunClient {
public:
  SrunClient(const String& server,
             const String& defaultAcId,
             const String& n,
             const String& type,
             const String& enc,
             bool md5EmptyPassword,
             unsigned long httpTimeoutMs);

  SrunOnlineInfo onlineInfo();
  bool isOnline();
  bool logoutOnlineUser(String* username = nullptr);
  SrunLoginResult login(const String& username, const String& password);

  const String& ip() const {
    return ip_;
  }

  const String& acId() const {
    return acId_;
  }

private:
  bool getLoginPage();
  bool getChallenge(const String& username);
  bool sendLoginRequest(const String& username,
                        const String& password,
                        String& response,
                        int& httpCode);

  bool httpGet(const String& url, String& response, int& httpCode);
  bool parsePortalVar(const String& text, const String& key, String& value) const;
  bool parseJsonString(const String& text, const String& key, String& value) const;
  bool parseJsonUint32(const String& text, const String& key, uint32_t& value) const;
  String makeCallback(const char* prefix) const;
  String makeTimestamp() const;
  String buildInfoJson(const String& username, const String& password) const;
  String compactResponseMessage(const String& response) const;
  void printHttpResponseSummary(const char* label, int httpCode, const String& response) const;
  bool logoutWithDm(const SrunOnlineInfo& info);
  bool logoutWithPortal(const SrunOnlineInfo& info);

  String server_;
  String loginPageUrl_;
  String challengeUrl_;
  String portalUrl_;
  String radUserDmUrl_;
  String userInfoUrl_;

  String acId_;
  String n_;
  String type_;
  String enc_;
  bool md5EmptyPassword_;
  unsigned long httpTimeoutMs_;

  String ip_;
  String token_;
};
