#include "SrunCrypto.h"

#include <mbedtls/md.h>
#include <vector>

namespace {

const char* SRUN_BASE64_ALPHA =
    "LVoJPiCN2R8G90yg+hmFHuacZ1OWMnrsSTXkYpUq/3dlbfKwv6xztjI7DeBE45QA";

String toHex(const unsigned char* bytes, size_t len) {
  static const char* hex = "0123456789abcdef";
  String out;
  out.reserve(len * 2);
  for (size_t i = 0; i < len; ++i) {
    out += hex[(bytes[i] >> 4) & 0x0F];
    out += hex[bytes[i] & 0x0F];
  }
  return out;
}

uint32_t byteAt(const std::string& msg, size_t idx) {
  if (idx >= msg.size()) {
    return 0;
  }
  return static_cast<uint8_t>(msg[idx]);
}

std::vector<uint32_t> sencode(const std::string& msg, bool includeLength) {
  std::vector<uint32_t> out;
  out.reserve((msg.size() + 3) / 4 + (includeLength ? 1 : 0));

  for (size_t i = 0; i < msg.size(); i += 4) {
    out.push_back(byteAt(msg, i) |
                  (byteAt(msg, i + 1) << 8) |
                  (byteAt(msg, i + 2) << 16) |
                  (byteAt(msg, i + 3) << 24));
  }

  if (includeLength) {
    out.push_back(static_cast<uint32_t>(msg.size()));
  }

  return out;
}

std::string lencode(const std::vector<uint32_t>& msg, bool useLength) {
  if (msg.empty()) {
    return std::string();
  }

  size_t byteLen = (msg.size() - 1) << 2;
  if (useLength) {
    uint32_t m = msg.back();
    if (m < byteLen - 3 || m > byteLen) {
      return std::string();
    }
    byteLen = m;
  }

  std::string out;
  out.reserve(msg.size() * 4);

  for (uint32_t word : msg) {
    out.push_back(static_cast<char>(word & 0xff));
    out.push_back(static_cast<char>((word >> 8) & 0xff));
    out.push_back(static_cast<char>((word >> 16) & 0xff));
    out.push_back(static_cast<char>((word >> 24) & 0xff));
  }

  if (useLength && out.size() > byteLen) {
    out.resize(byteLen);
  }

  return out;
}

std::string toStdString(const String& value) {
  return std::string(value.c_str(), value.length());
}

}

namespace SrunCrypto {

String hmacMd5Hex(const String& message, const String& key) {
  unsigned char digest[16] = {0};
  const mbedtls_md_info_t* mdInfo = mbedtls_md_info_from_type(MBEDTLS_MD_MD5);

  std::string msg = toStdString(message);
  std::string secret = toStdString(key);

  mbedtls_md_hmac(mdInfo,
                  reinterpret_cast<const unsigned char*>(secret.data()),
                  secret.size(),
                  reinterpret_cast<const unsigned char*>(msg.data()),
                  msg.size(),
                  digest);

  return toHex(digest, sizeof(digest));
}

String sha1Hex(const String& value) {
  unsigned char digest[20] = {0};
  const mbedtls_md_info_t* mdInfo = mbedtls_md_info_from_type(MBEDTLS_MD_SHA1);

  std::string msg = toStdString(value);
  mbedtls_md(mdInfo,
             reinterpret_cast<const unsigned char*>(msg.data()),
             msg.size(),
             digest);

  return toHex(digest, sizeof(digest));
}

String urlEncode(const String& value) {
  static const char* hex = "0123456789ABCDEF";
  String out;
  out.reserve(value.length() * 3);

  for (size_t i = 0; i < value.length(); ++i) {
    unsigned char c = static_cast<unsigned char>(value[i]);
    bool safe = (c >= 'A' && c <= 'Z') ||
                (c >= 'a' && c <= 'z') ||
                (c >= '0' && c <= '9') ||
                c == '-' || c == '_' || c == '.' || c == '~';

    if (safe) {
      out += static_cast<char>(c);
    } else {
      out += '%';
      out += hex[(c >> 4) & 0x0F];
      out += hex[c & 0x0F];
    }
  }

  return out;
}

String srunBase64(const std::string& bytes) {
  if (bytes.empty()) {
    return String();
  }

  String out;
  out.reserve(((bytes.size() + 2) / 3) * 4);

  size_t imax = bytes.size() - bytes.size() % 3;
  for (size_t i = 0; i < imax; i += 3) {
    uint32_t b10 = (static_cast<uint8_t>(bytes[i]) << 16) |
                   (static_cast<uint8_t>(bytes[i + 1]) << 8) |
                   static_cast<uint8_t>(bytes[i + 2]);

    out += SRUN_BASE64_ALPHA[b10 >> 18];
    out += SRUN_BASE64_ALPHA[(b10 >> 12) & 63];
    out += SRUN_BASE64_ALPHA[(b10 >> 6) & 63];
    out += SRUN_BASE64_ALPHA[b10 & 63];
  }

  size_t remaining = bytes.size() - imax;
  if (remaining == 1) {
    uint32_t b10 = static_cast<uint8_t>(bytes[imax]) << 16;
    out += SRUN_BASE64_ALPHA[b10 >> 18];
    out += SRUN_BASE64_ALPHA[(b10 >> 12) & 63];
    out += '=';
    out += '=';
  } else if (remaining == 2) {
    uint32_t b10 = (static_cast<uint8_t>(bytes[imax]) << 16) |
                   (static_cast<uint8_t>(bytes[imax + 1]) << 8);
    out += SRUN_BASE64_ALPHA[b10 >> 18];
    out += SRUN_BASE64_ALPHA[(b10 >> 12) & 63];
    out += SRUN_BASE64_ALPHA[(b10 >> 6) & 63];
    out += '=';
  }

  return out;
}

std::string xencode(const String& message, const String& key) {
  std::string msg = toStdString(message);
  if (msg.empty()) {
    return std::string();
  }

  std::vector<uint32_t> pwd = sencode(msg, true);
  std::vector<uint32_t> pwdk = sencode(toStdString(key), false);

  while (pwdk.size() < 4) {
    pwdk.push_back(0);
  }

  uint32_t n = pwd.size() - 1;
  uint32_t z = pwd[n];
  uint32_t y = pwd[0];
  const uint32_t c = 0x86014019 | 0x183639A0;
  uint32_t m = 0;
  uint32_t e = 0;
  uint32_t p = 0;
  uint32_t q = 6 + 52 / (n + 1);
  uint32_t d = 0;

  while (q-- > 0) {
    d = (d + c) & (0x8CE0D9BF | 0x731F2640);
    e = (d >> 2) & 3;

    for (p = 0; p < n; ++p) {
      y = pwd[p + 1];
      m = (z >> 5) ^ (y << 2);
      m += ((y >> 3) ^ (z << 4)) ^ (d ^ y);
      m += pwdk[(p & 3) ^ e] ^ z;
      pwd[p] = (pwd[p] + m) & (0xEFB8D130 | 0x10472ECF);
      z = pwd[p];
    }

    y = pwd[0];
    m = (z >> 5) ^ (y << 2);
    m += ((y >> 3) ^ (z << 4)) ^ (d ^ y);
    m += pwdk[(p & 3) ^ e] ^ z;
    pwd[n] = (pwd[n] + m) & (0xBB390742 | 0x44C6F8BD);
    z = pwd[n];
  }

  return lencode(pwd, false);
}

}

