// A JSON-like value. Holds level files, scene objects and the scene layout alike.
#pragma once
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

class Value {
public:
  enum Type : uint8_t { Null, Bool, Number, String, Array, Object };
  using Member = std::pair<std::string, Value>;
  Value() = default;
  Value(bool b) : type_(Bool), num_(b) {}
  Value(double n) : type_(Number), num_(n) {}
  Value(float n) : type_(Number), num_(n) {}
  Value(int n) : type_(Number), num_(n) {}
  Value(uint32_t n) : type_(Number), num_(n) {}
  Value(const char* s) : type_(String), str_(s) {}
  Value(std::string s) : type_(String), str_(std::move(s)) {}
  static Value array(std::vector<Value> v = {}) { Value r; r.type_ = Array; r.arr_ = std::move(v); return r; }
  static Value object(std::vector<Member> m = {}) { Value r; r.type_ = Object; r.obj_ = std::move(m); return r; }

  Type type() const { return type_; }
  bool isNull() const { return type_ == Null; }
  bool isObject() const { return type_ == Object; }
  bool isArray() const { return type_ == Array; }
  bool isString() const { return type_ == String; }
  bool isNumber() const { return type_ == Number; }
  double num(double other = 0) const { return type_ == Number || type_ == Bool ? num_ : other; }
  float f(float other = 0) const { return float(num(other)); }
  int i(int other = 0) const { double n = num(other); return n > 2147483647.0 ? int(uint32_t(n)) : n < -2147483648.0 ? other : int(n); }
  bool truthy() const { return type_ == Number || type_ == Bool ? num_ != 0 : type_ != Null; }
  const std::string& str() const { static const std::string none; return type_ == String ? str_ : none; }

  size_t size() const { return type_ == Array ? arr_.size() : type_ == Object ? obj_.size() : 0; }
  std::vector<Value>& items() { if (type_ != Array) *this = array(); return arr_; }
  const std::vector<Value>& items() const { static const std::vector<Value> none; return type_ == Array ? arr_ : none; }
  std::vector<Member>& members() { if (type_ != Object) *this = object(); return obj_; }
  const std::vector<Member>& members() const { static const std::vector<Member> none; return type_ == Object ? obj_ : none; }
  /** Element or member; a shared null if absent. */
  const Value& operator[](size_t i) const { return i < items().size() ? arr_[i] : nothing(); }
  const Value& operator[](int i) const { return (*this)[size_t(i)]; }
  const Value& operator[](const char* key) const { const Value* v = find(key); return v ? *v : nothing(); }
  const Value* find(const std::string& key) const { if (type_ == Object) for (auto& [k, v] : obj_) if (k == key) return &v; return nullptr; }
  /** Member to write to, added if absent. */
  Value& at(const std::string& key) { if (type_ != Object) *this = object(); for (auto& [k, v] : obj_) if (k == key) return v; obj_.emplace_back(key, Value()); return obj_.back().second; }
  void erase(const std::string& key) { if (type_ == Object) std::erase_if(obj_, [&](auto& m) { return m.first == key; }); }
  bool operator==(const Value& o) const { return type_ == o.type_ && num_ == o.num_ && str_ == o.str_ && arr_ == o.arr_ && obj_ == o.obj_; }

  std::string dump(bool pretty = false) const { std::string s; write(s, pretty, 0); return s; }
  /** Returns false on malformed text. */
  static bool parse(const std::string& text, Value& out);

private:
  static const Value& nothing() { static const Value v; return v; }
  void write(std::string& s, bool pretty, int depth) const;
  Type type_ = Null;
  double num_ = 0;
  std::string str_;
  std::vector<Value> arr_;
  std::vector<Member> obj_;
};
