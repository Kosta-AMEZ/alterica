#include "script.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <sstream>
#include <stdexcept>

const ScriptNode* ScriptNode::find(const std::string& k) const {
  for (const auto& it : items) if (it.key == k) return &it;
  return nullptr;
}
std::vector<const ScriptNode*> ScriptNode::all(const std::string& k) const {
  std::vector<const ScriptNode*> r;
  for (const auto& it : items) if (it.key == k) r.push_back(&it);
  return r;
}
std::string ScriptNode::str(const std::string& k, const std::string& def) const {
  const ScriptNode* n = find(k);
  return n && !n->block ? n->value : def;
}
double ScriptNode::asNum() const { return block ? 0 : std::strtod(value.c_str(), nullptr); }
double ScriptNode::num(const std::string& k, double def) const {
  const ScriptNode* n = find(k);
  return n && !n->block ? n->asNum() : def;
}
bool ScriptNode::flag(const std::string& k, bool def) const {
  const ScriptNode* n = find(k);
  if (!n || n->block) return def;
  return n->value == "yes" || n->value == "true" || n->value == "1";
}
std::vector<double> ScriptNode::numbers() const {
  std::vector<double> r;
  r.reserve(items.size());
  for (const auto& it : items) if (it.key.empty() && !it.block) r.push_back(it.asNum());
  return r;
}
std::vector<std::string> ScriptNode::words() const {
  std::vector<std::string> r;
  for (const auto& it : items) if (it.key.empty() && !it.block) r.push_back(it.value);
  return r;
}
std::vector<double> ScriptNode::nums(const std::string& k) const {
  const ScriptNode* n = find(k);
  return n && n->block ? n->numbers() : std::vector<double>{};
}

ScriptNode& ScriptNode::add(const std::string& k, const std::string& v) {
  block = true;
  items.push_back(ScriptNode{k, v, false, {}});
  return items.back();
}
ScriptNode& ScriptNode::add(const std::string& k, double v) { return add(k, fmtNum(v)); }
ScriptNode& ScriptNode::addBlock(const std::string& k) {
  block = true;
  ScriptNode n; n.key = k; n.block = true;
  items.push_back(std::move(n));
  return items.back();
}
void ScriptNode::addNums(const std::string& k, const std::vector<double>& v) {
  ScriptNode& b = addBlock(k);
  b.items.reserve(v.size());
  for (double x : v) b.push(x);
}
void ScriptNode::push(double v) { block = true; items.push_back(ScriptNode{"", fmtNum(v), false, {}}); }
void ScriptNode::push(const std::string& v) { block = true; items.push_back(ScriptNode{"", v, false, {}}); }

std::string fmtNum(double v) {
  if (v == (long long)v && v > -1e15 && v < 1e15) return std::to_string((long long)v);
  char buf[64];
  std::snprintf(buf, sizeof buf, "%.10g", v);
  return buf;
}
std::string quoteStr(const std::string& s) {
  std::string r = "\"";
  for (char c : s) { if (c == '"') r += '\''; else if (c == '\n') r += ' '; else r += c; }
  return r + "\"";
}

namespace {
struct Lexer {
  const char* p; const char* end; int line = 1; std::string name;
  enum Kind { END, WORD, EQ, OPEN, CLOSE };
  Kind kind = END; std::string tok;
  [[noreturn]] void fail(const char* what) {
    throw std::runtime_error(name + ":" + std::to_string(line) + ": " + what);
  }
  void next() {
    for (;;) {
      while (p < end && (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n')) { if (*p == '\n') line++; p++; }
      if (p < end && *p == '#') { while (p < end && *p != '\n') p++; continue; }
      break;
    }
    if (p >= end) { kind = END; return; }
    char c = *p;
    if (c == '=') { kind = EQ; p++; return; }
    if (c == '{') { kind = OPEN; p++; return; }
    if (c == '}') { kind = CLOSE; p++; return; }
    kind = WORD; tok.clear();
    if (c == '"') {
      p++;
      while (p < end && *p != '"') { if (*p == '\n') line++; tok += *p++; }
      if (p >= end) fail("unclosed quote");
      p++;
      return;
    }
    while (p < end && !std::strchr(" \t\r\n={}#\"", *p)) tok += *p++;
  }
};
void parseBlock(Lexer& L, ScriptNode& into, bool top) {
  into.block = true;
  for (;;) {
    if (L.kind == Lexer::END) { if (!top) L.fail("missing }"); return; }
    if (L.kind == Lexer::CLOSE) { if (top) L.fail("unexpected }"); L.next(); return; }
    if (L.kind == Lexer::EQ) L.fail("unexpected =");
    if (L.kind == Lexer::OPEN) {
      L.next();
      ScriptNode n; parseBlock(L, n, false);
      into.items.push_back(std::move(n));
      continue;
    }
    std::string w = L.tok;
    L.next();
    if (L.kind == Lexer::EQ) {
      L.next();
      ScriptNode n; n.key = w;
      if (L.kind == Lexer::OPEN) { L.next(); parseBlock(L, n, false); }
      else if (L.kind == Lexer::WORD) { n.value = L.tok; L.next(); }
      else L.fail("expected a value after =");
      into.items.push_back(std::move(n));
    } else {
      ScriptNode n; n.value = w;
      into.items.push_back(std::move(n));
    }
  }
}
void writeNode(std::string& out, const ScriptNode& n, int depth) {
  bool flat = true;  // short blocks of plain values stay on one line
  for (const auto& it : n.items) if (it.block) { flat = false; break; }
  if (n.items.size() > 12 && !n.items.empty() && !n.items[0].key.empty()) flat = false;
  for (size_t i = 0; i < n.items.size(); i++) {
    const ScriptNode& it = n.items[i];
    if (!flat) out.append(depth, '\t');
    if (!it.key.empty()) { out += it.key; out += " = "; }
    if (it.block) {
      out += "{";
      bool innerFlat = true;
      for (const auto& c : it.items) if (c.block) { innerFlat = false; break; }
      if (it.items.size() > 12 && !it.items.empty() && !it.items[0].key.empty()) innerFlat = false;
      if (innerFlat) { out += " "; writeNode(out, it, depth + 1); out += "}"; }
      else { out += "\n"; writeNode(out, it, depth + 1); out.append(depth, '\t'); out += "}"; }
    } else {
      bool needQuote = it.value.empty() || it.value.find_first_of(" \t\n={}#\"") != std::string::npos;
      out += needQuote ? quoteStr(it.value) : it.value;
    }
    out += flat ? " " : "\n";
  }
}
}  // namespace

ScriptNode parseScript(const std::string& text, const std::string& name) {
  Lexer L; L.p = text.data(); L.end = text.data() + text.size(); L.name = name;
  L.next();
  ScriptNode root;
  parseBlock(L, root, true);
  return root;
}
ScriptNode loadScript(const std::string& path) {
  std::ifstream f(path, std::ios::binary);
  if (!f) throw std::runtime_error("cannot open " + path);
  std::stringstream ss; ss << f.rdbuf();
  return parseScript(ss.str(), path);
}
std::string writeScript(const ScriptNode& root) {
  std::string out;
  for (const auto& it : root.items) {
    ScriptNode wrap; wrap.block = true; wrap.items.push_back(it);
    std::string line;
    writeNode(line, wrap, 0);
    out += line;
    if (out.empty() || out.back() != '\n') out += "\n";
  }
  return out;
}
