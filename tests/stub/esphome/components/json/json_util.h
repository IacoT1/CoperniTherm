#pragma once
// Tiny ArduinoJson look-alike: the interface used by tstat_mqtt.h, working for
// flat objects (strings, numbers, true / false / null), which is all it reads.
#include <cstddef>
#include <cstdlib>
#include <string>
#include <utility>
#include <vector>
#ifndef ARDUINOJSON_VERSION_MAJOR
#define ARDUINOJSON_VERSION_MAJOR 7
#endif
struct JsonStubValue {
  enum { NUL, BOOL, NUM, STR } type = NUL;
  bool b = false;
  double n = 0;
  std::string s;
};
using JsonStubData = std::vector<std::pair<std::string, JsonStubValue>>;

class JsonVariant {
 public:
  explicit JsonVariant(const JsonStubValue *v = nullptr) : v_(v) {}
  template<typename T> bool is() const;
  template<typename T> T as() const;
  bool isNull() const { return v_ == nullptr || v_->type == JsonStubValue::NUL; }

 private:
  const JsonStubValue *v_;
};
template<> inline bool JsonVariant::is<bool>() const { return v_->type == JsonStubValue::BOOL; }
template<> inline bool JsonVariant::is<float>() const { return v_->type == JsonStubValue::NUM; }
template<> inline bool JsonVariant::is<const char *>() const { return v_->type == JsonStubValue::STR; }
template<> inline bool JsonVariant::as<bool>() const { return v_->b; }
template<> inline float JsonVariant::as<float>() const { return (float) v_->n; }
template<> inline double JsonVariant::as<double>() const { return v_->n; }
template<> inline const char *JsonVariant::as<const char *>() const { return v_->s.c_str(); }

class JsonString {
 public:
  explicit JsonString(const char *s) : s_(s) {}
  const char *c_str() const { return s_; }

 private:
  const char *s_;
};
class JsonPair {
 public:
  explicit JsonPair(const JsonStubData::value_type *p) : p_(p) {}
  JsonString key() const { return JsonString(p_->first.c_str()); }
  JsonVariant value() const { return JsonVariant(&p_->second); }

 private:
  const JsonStubData::value_type *p_;
};
class JsonObjectIterator {
 public:
  explicit JsonObjectIterator(const JsonStubData::value_type *p) : p_(p) {}
  JsonPair operator*() const { return JsonPair(p_); }
  JsonObjectIterator &operator++() {
    ++p_;
    return *this;
  }
  bool operator!=(const JsonObjectIterator &o) const { return p_ != o.p_; }

 private:
  const JsonStubData::value_type *p_;
};
class JsonObject {
 public:
  explicit JsonObject(const JsonStubData *d = nullptr) : d_(d) {}
  bool isNull() const { return d_ == nullptr; }
  JsonObjectIterator begin() const { return JsonObjectIterator(d_->data()); }
  JsonObjectIterator end() const { return JsonObjectIterator(d_->data() + d_->size()); }

 private:
  const JsonStubData *d_;
};
class JsonDocument {
 public:
  template<typename T> T as() { return T(object ? &data : nullptr); }
  JsonStubData data;
  bool object = false;
};
class DynamicJsonDocument : public JsonDocument {
 public:
  explicit DynamicJsonDocument(size_t) {}
};
class DeserializationError {
 public:
  explicit DeserializationError(bool e) : e_(e) {}
  explicit operator bool() const { return e_; }

 private:
  bool e_;
};

template<typename D> DeserializationError deserializeJson(D &doc, const std::string &in) {
  const char *p = in.c_str();
  auto ws = [&] { while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n') p++; };
  auto string = [&](std::string &o) {
    if (*p != '"') return false;
    for (p++; *p != '\0' && *p != '"'; p++) {
      if (*p == '\\' && p[1] != '\0') {
        p++;
        o += *p == 'n' ? '\n' : (*p == 't' ? '\t' : *p);
      } else {
        o += *p;
      }
    }
    if (*p != '"') return false;
    p++;
    return true;
  };
  auto word = [&](const char *w) {
    const size_t n = std::string(w).size();
    if (std::string(p).compare(0, n, w) != 0) return false;
    p += n;
    return true;
  };
  const DeserializationError bad(true), good(false);
  ws();
  if (*p != '{') return bad;
  p++;
  ws();
  while (*p != '}') {
    std::pair<std::string, JsonStubValue> e;
    if (!string(e.first)) return bad;
    ws();
    if (*p++ != ':') return bad;
    ws();
    JsonStubValue &v = e.second;
    if (*p == '"') {
      v.type = JsonStubValue::STR;
      if (!string(v.s)) return bad;
    } else if (word("true") || word("false")) {
      v.type = JsonStubValue::BOOL;
      v.b = p[-2] == 'u';
    } else if (!word("null")) {
      char *end = nullptr;
      v.type = JsonStubValue::NUM;
      v.n = strtod(p, &end);
      if (end == p) return bad;
      p = end;
    }
    doc.data.push_back(e);
    ws();
    if (*p == ',') {
      p++;
      ws();
    } else if (*p != '}') {
      return bad;
    }
  }
  doc.object = true;
  return good;
}
