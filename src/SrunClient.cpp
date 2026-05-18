#include "SrunClient.h"

#include <HTTPClient.h>
#include <WiFiClient.h>

#include "SrunCrypto.h"

namespace {

const char* USER_AGENT =
    "Mozilla/5.0 (Windows NT 10.0; WOW64) AppleWebKit/537.36 "
    "(KHTML, like Gecko) Chrome/63.0.3239.26 Safari/537.36";

bool isNameChar(char c) {
  return (c >= 'A' && c <= 'Z') ||
         (c >= 'a' && c <= 'z') ||
         (c >= '0' && c <= '9') ||
         c == '_';
}

}

SrunClient::SrunClient(const String& server,
                       const String& defaultAcId,
                       const String& n,
                       const String& type,
                       const String& enc,
                       bool md5EmptyPassword,
                       unsigned long httpTimeoutMs)
    : server_(server),
      acId_(defaultAcId),
      n_(n),
      type_(type),
      enc_(enc),
      md5EmptyPassword_(md5EmptyPassword),
      httpTimeoutMs_(httpTimeoutMs) {
  loginPageUrl_ = "http://" + server_ + "/srun_portal_pc?ac_id=" + acId_ + "&theme=pro";
  challengeUrl_ = "http://" + server_ + "/cgi-bin/get_challenge";
  portalUrl_ = "http://" + server_ + "/cgi-bin/srun_portal";
  radUserDmUrl_ = "http://" + server_ + "/cgi-bin/rad_user_dm";
  userInfoUrl_ = "http://" + server_ + "/cgi-bin/rad_user_info";
}

SrunOnlineInfo SrunClient::onlineInfo() {
  SrunOnlineInfo info;
  String callback = makeCallback("jQuery");
  String url = userInfoUrl_ + "?callback=" + callback + "&_=" + String(millis());

  String response;
  int httpCode = 0;
  if (!httpGet(url, response, httpCode)) {
    info.httpCode = httpCode;
    return info;
  }

  info.httpCode = httpCode;
  info.online = response.indexOf("\"error\":\"ok\"") >= 0 ||
                response.indexOf("\"code\":0") >= 0 ||
                response.indexOf("\"code\":\"0\"") >= 0;

  parseJsonString(response, "user_name", info.username) ||
      parseJsonString(response, "username", info.username);

  parseJsonString(response, "online_ip", info.ip) ||
      parseJsonString(response, "ip", info.ip);

  parseJsonUint32(response, "keepalive_time", info.serverTime) ||
      parseJsonUint32(response, "st", info.serverTime) ||
      parseJsonUint32(response, "add_time", info.serverTime);

  return info;
}

bool SrunClient::isOnline() {
  return onlineInfo().online;
}

bool SrunClient::logoutOnlineUser(String* username) {
  SrunOnlineInfo info = onlineInfo();
  if (username != nullptr) {
    *username = info.username;
  }

  if (!info.online) {
    return true;
  }

  getLoginPage();

  if (info.ip.length() > 0) {
    ip_ = info.ip;
  }

  Serial.printf("[srun] Logout target user=%s ip=%s ac_id=%s\n",
                info.username.length() > 0 ? info.username.c_str() : "(unknown)",
                ip_.length() > 0 ? ip_.c_str() : "(unknown)",
                acId_.c_str());

  if (info.username.length() > 0 && logoutWithDm(info)) {
    return true;
  }

  Serial.println("[srun] DM logout did not verify; trying portal logout fallback");
  return logoutWithPortal(info);
}

bool SrunClient::logoutWithDm(const SrunOnlineInfo& info) {
  const String unbind = "1";
  uint32_t logoutTime = info.serverTime > 0
                            ? info.serverTime
                            : static_cast<uint32_t>(1700000000UL + millis() / 1000UL);
  String time = String(logoutTime);
  String sign = SrunCrypto::sha1Hex(time + info.username + ip_ + unbind + time);

  String url = radUserDmUrl_ +
               "?callback=" + makeCallback("jQuery") +
               "&ip=" + SrunCrypto::urlEncode(ip_) +
               "&username=" + SrunCrypto::urlEncode(info.username) +
               "&time=" + SrunCrypto::urlEncode(time) +
               "&unbind=" + unbind +
               "&sign=" + SrunCrypto::urlEncode(sign) +
               "&_=" + makeTimestamp();

  String response;
  int httpCode = 0;
  bool requestOk = httpGet(url, response, httpCode);
  printHttpResponseSummary("DM logout", httpCode, response);

  if (!requestOk) {
    return false;
  }

  delay(1800);
  SrunOnlineInfo after = onlineInfo();
  if (!after.online) {
    Serial.println("[srun] DM logout verified: offline");
    return true;
  }

  if (after.username.length() > 0 && after.username != info.username) {
    Serial.printf("[srun] DM logout verified: online user changed to %s\n", after.username.c_str());
    return true;
  }

  Serial.printf("[srun] DM logout not verified. Still online as %s\n",
                after.username.length() > 0 ? after.username.c_str() : "(unknown)");
  return false;
}

bool SrunClient::logoutWithPortal(const SrunOnlineInfo& info) {
  String encodedUsername = SrunCrypto::urlEncode(info.username);
  String encodedAcId = SrunCrypto::urlEncode(acId_);
  String encodedIp = SrunCrypto::urlEncode(ip_);

  String urls[3];
  String ts0 = makeTimestamp();
  urls[0] = portalUrl_ +
            "?callback=" + makeCallback("jQuery") +
            "&action=logout" +
            "&ac_id=" + encodedAcId +
            "&ip=" + encodedIp +
            "&username=" + encodedUsername +
            "&_=" + ts0;

  String ts1 = makeTimestamp();
  urls[1] = portalUrl_ +
            "?callback=" + makeCallback("jQuery") +
            "&action=logout" +
            "&username=" + encodedUsername +
            "&ac_id=" + encodedAcId +
            "&ip=" + encodedIp +
            "&type=" + SrunCrypto::urlEncode(type_) +
            "&n=" + SrunCrypto::urlEncode(n_) +
            "&_=" + ts1;

  String ts2 = makeTimestamp();
  urls[2] = portalUrl_ +
            "?callback=" + makeCallback("jQuery") +
            "&action=logout" +
            "&ac_id=" + encodedAcId +
            "&ip=" + encodedIp +
            "&_=" + ts2;

  for (size_t i = 0; i < 3; ++i) {
    String response;
    int httpCode = 0;
    bool requestOk = httpGet(urls[i], response, httpCode);
    char label[24];
    snprintf(label, sizeof(label), "Portal logout %u", static_cast<unsigned>(i + 1));
    printHttpResponseSummary(label, httpCode, response);

    if (!requestOk) {
      delay(1000);
      continue;
    }

    delay(1500);
    SrunOnlineInfo after = onlineInfo();
    if (!after.online) {
      Serial.println("[srun] Logout verified: offline");
      return true;
    }

    if (after.username.length() > 0 && after.username != info.username) {
      Serial.printf("[srun] Logout verified: online user changed to %s\n", after.username.c_str());
      return true;
    }

    Serial.printf("[srun] Logout not verified yet. Still online as %s\n",
                  after.username.length() > 0 ? after.username.c_str() : "(unknown)");
  }

  return false;
}

SrunLoginResult SrunClient::login(const String& username, const String& password) {
  SrunLoginResult result;

  Serial.println("[srun] Fetching portal page");
  if (!getLoginPage()) {
    result.message = "failed to fetch or parse portal page";
    return result;
  }

  Serial.printf("[srun] Portal IP=%s AC_ID=%s\n", ip_.c_str(), acId_.c_str());

  Serial.println("[srun] Fetching challenge token");
  if (!getChallenge(username)) {
    result.message = "failed to fetch or parse challenge token";
    result.ip = ip_;
    return result;
  }

  String response;
  int httpCode = 0;
  Serial.println("[srun] Sending login request");
  if (!sendLoginRequest(username, password, response, httpCode)) {
    result.message = "login request failed";
    result.httpCode = httpCode;
    result.ip = ip_;
    return result;
  }

  result.httpCode = httpCode;
  result.ip = ip_;
  result.message = compactResponseMessage(response);

  printHttpResponseSummary("Login response", httpCode, response);

  SrunOnlineInfo info;
  for (uint8_t i = 0; i < 6; ++i) {
    delay(i == 0 ? 200 : 800);
    info = onlineInfo();
    if (info.online && (info.username.length() == 0 || info.username == username)) {
      break;
    }
  }

  result.onlineUsername = info.username;
  result.ok = info.online &&
              (info.username.length() == 0 || info.username == username);
  return result;
}

bool SrunClient::getLoginPage() {
  String response;
  int httpCode = 0;
  if (!httpGet(loginPageUrl_, response, httpCode)) {
    return false;
  }

  String parsedIp;
  if (!parsePortalVar(response, "ip", parsedIp)) {
    return false;
  }
  ip_ = parsedIp;

  String parsedAcId;
  if (parsePortalVar(response, "acid", parsedAcId) && parsedAcId.length() > 0) {
    acId_ = parsedAcId;
  }

  return true;
}

bool SrunClient::getChallenge(const String& username) {
  String ts = makeTimestamp();
  String url = challengeUrl_ +
               "?callback=" + makeCallback("jsonp") +
               "&username=" + SrunCrypto::urlEncode(username) +
               "&ip=" + SrunCrypto::urlEncode(ip_) +
               "&_=" + ts;

  String response;
  int httpCode = 0;
  if (!httpGet(url, response, httpCode)) {
    return false;
  }

  return parseJsonString(response, "challenge", token_);
}

bool SrunClient::sendLoginRequest(const String& username,
                                  const String& password,
                                  String& response,
                                  int& httpCode) {
  String info = buildInfoJson(username, password);
  String encryptedInfo = "{SRBX1}" + SrunCrypto::srunBase64(SrunCrypto::xencode(info, token_));

  String md5 = md5EmptyPassword_
                   ? SrunCrypto::hmacMd5Hex("", token_)
                   : SrunCrypto::hmacMd5Hex(password, token_);

  String encryptedMd5 = "{MD5}" + md5;

  String chkstr;
  chkstr.reserve(token_.length() * 7 + username.length() + md5.length() +
                 acId_.length() + ip_.length() + n_.length() + type_.length() +
                 encryptedInfo.length());
  chkstr += token_ + username;
  chkstr += token_ + md5;
  chkstr += token_ + acId_;
  chkstr += token_ + ip_;
  chkstr += token_ + n_;
  chkstr += token_ + type_;
  chkstr += token_ + encryptedInfo;

  String chksum = SrunCrypto::sha1Hex(chkstr);

  String ts = makeTimestamp();
  String url = portalUrl_ +
               "?callback=" + makeCallback("jQuery") +
               "&action=login" +
               "&username=" + SrunCrypto::urlEncode(username) +
               "&password=" + SrunCrypto::urlEncode(encryptedMd5) +
               "&os=Windows+10" +
               "&name=Windows" +
               "&double_stack=0" +
               "&chksum=" + SrunCrypto::urlEncode(chksum) +
               "&info=" + SrunCrypto::urlEncode(encryptedInfo) +
               "&ac_id=" + SrunCrypto::urlEncode(acId_) +
               "&ip=" + SrunCrypto::urlEncode(ip_) +
               "&n=" + SrunCrypto::urlEncode(n_) +
               "&type=" + SrunCrypto::urlEncode(type_) +
               "&_=" + ts;

  return httpGet(url, response, httpCode);
}

bool SrunClient::httpGet(const String& url, String& response, int& httpCode) {
  WiFiClient wifiClient;
  HTTPClient http;

  http.setTimeout(httpTimeoutMs_);
  http.setReuse(false);

  if (!http.begin(wifiClient, url)) {
    httpCode = -1;
    return false;
  }

  http.addHeader("User-Agent", USER_AGENT);
  http.addHeader("Accept", "*/*");
  http.addHeader("Referer", loginPageUrl_);
  httpCode = http.GET();

  if (httpCode > 0) {
    response = http.getString();
  }

  http.end();
  return httpCode == HTTP_CODE_OK;
}

bool SrunClient::parsePortalVar(const String& text, const String& key, String& value) const {
  int pos = text.indexOf(key);
  while (pos >= 0) {
    bool leftOk = pos == 0 || !isNameChar(text.charAt(pos - 1));
    int afterKey = pos + key.length();
    bool rightOk = afterKey >= text.length() || !isNameChar(text.charAt(afterKey));

    if (leftOk && rightOk) {
      int cursor = afterKey;
      while (cursor < text.length() && isspace(static_cast<unsigned char>(text.charAt(cursor)))) {
        ++cursor;
      }

      if (cursor < text.length() && text.charAt(cursor) == ':') {
        ++cursor;
        while (cursor < text.length() && isspace(static_cast<unsigned char>(text.charAt(cursor)))) {
          ++cursor;
        }

        if (cursor < text.length() && text.charAt(cursor) == '"') {
          int end = text.indexOf('"', cursor + 1);
          if (end > cursor) {
            value = text.substring(cursor + 1, end);
            return true;
          }
        }
      }
    }

    pos = text.indexOf(key, pos + key.length());
  }

  return false;
}

bool SrunClient::parseJsonString(const String& text, const String& key, String& value) const {
  String pattern = "\"" + key + "\":\"";
  int start = text.indexOf(pattern);
  if (start < 0) {
    return false;
  }

  start += pattern.length();
  int end = text.indexOf('"', start);
  if (end < start) {
    return false;
  }

  value = text.substring(start, end);
  return true;
}

bool SrunClient::parseJsonUint32(const String& text, const String& key, uint32_t& value) const {
  String pattern = "\"" + key + "\":";
  int start = text.indexOf(pattern);
  if (start < 0) {
    return false;
  }

  start += pattern.length();
  while (start < text.length() && isspace(static_cast<unsigned char>(text.charAt(start)))) {
    ++start;
  }

  bool quoted = start < text.length() && text.charAt(start) == '"';
  if (quoted) {
    ++start;
  }

  int end = start;
  while (end < text.length() && isdigit(static_cast<unsigned char>(text.charAt(end)))) {
    ++end;
  }

  if (end == start) {
    return false;
  }

  value = static_cast<uint32_t>(strtoul(text.substring(start, end).c_str(), nullptr, 10));
  return true;
}

String SrunClient::makeCallback(const char* prefix) const {
  return String(prefix) + makeTimestamp();
}

String SrunClient::makeTimestamp() const {
  return String(1700000000000ULL + static_cast<unsigned long long>(millis()));
}

String SrunClient::buildInfoJson(const String& username, const String& password) const {
  String info;
  info.reserve(username.length() + password.length() + ip_.length() + acId_.length() + enc_.length() + 80);
  info += "{\"username\":\"";
  info += username;
  info += "\",\"password\":\"";
  info += password;
  info += "\",\"ip\":\"";
  info += ip_;
  info += "\",\"acid\":\"";
  info += acId_;
  info += "\",\"enc_ver\":\"";
  info += enc_;
  info += "\"}";
  return info;
}

String SrunClient::compactResponseMessage(const String& response) const {
  String value;
  if (parseJsonString(response, "suc_msg", value) && value.length() > 0) {
    return value;
  }
  if (parseJsonString(response, "error_msg", value) && value.length() > 0) {
    return value;
  }
  if (parseJsonString(response, "res", value) && value.length() > 0) {
    return value;
  }
  if (parseJsonString(response, "error", value) && value.length() > 0) {
    return value;
  }

  if (response.length() <= 180) {
    return response;
  }

  return response.substring(0, 180);
}

void SrunClient::printHttpResponseSummary(const char* label, int httpCode, const String& response) const {
  String message = compactResponseMessage(response);
  Serial.printf("[srun] %s HTTP=%d len=%u message: %s\n",
                label,
                httpCode,
                static_cast<unsigned>(response.length()),
                message.length() > 0 ? message.c_str() : "(empty)");
}
