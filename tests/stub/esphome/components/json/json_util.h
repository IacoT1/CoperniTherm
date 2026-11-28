#pragma once
// tiny ArduinoJson look-alike (type checking only)
#include <cstddef>
#ifndef ARDUINOJSON_VERSION_MAJOR
#define ARDUINOJSON_VERSION_MAJOR 7
#endif
class JsonVariant {
 public:
  template<typename T> bool is() const;
  template<typename T> T as() const;
  bool isNull() const;
};
class JsonString { public: const char *c_str() const; };
class JsonPair { public: JsonString key() const; JsonVariant value() const; };
class JsonObjectIterator { public: JsonPair operator*() const; JsonObjectIterator &operator++(); bool operator!=(const JsonObjectIterator &) const; };
class JsonObject { public: bool isNull() const; JsonObjectIterator begin() const; JsonObjectIterator end() const; };
#if ARDUINOJSON_VERSION_MAJOR >= 7
class JsonDocument { public: template<typename T> T as(); };
#else
class DynamicJsonDocument { public: explicit DynamicJsonDocument(size_t); template<typename T> T as(); };
#endif
class DeserializationError { public: explicit operator bool() const; };
template<typename D> DeserializationError deserializeJson(D &doc, const std::string &input);
