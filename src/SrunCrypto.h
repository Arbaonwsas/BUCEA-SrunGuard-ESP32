#pragma once

#include <Arduino.h>
#include <string>

namespace SrunCrypto {

String hmacMd5Hex(const String& message, const String& key);
String sha1Hex(const String& value);
String urlEncode(const String& value);
String srunBase64(const std::string& bytes);
std::string xencode(const String& message, const String& key);

}

