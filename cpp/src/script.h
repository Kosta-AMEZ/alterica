// Reader and writer for the game's text files, in the style of Paradox scripts:
//   key = value
//   key = { key = value  other = { 1 2 3 } }
//   # comments run to the end of the line
#pragma once
#include <string>
#include <vector>

struct ScriptNode {
  std::string key;                 // empty for bare list items
  std::string value;               // the value when this is not a block
  bool block = false;
  std::vector<ScriptNode> items;   // the contents of a block

  // ---- reading ----
  const ScriptNode* find(const std::string& k) const;
  std::vector<const ScriptNode*> all(const std::string& k) const;
  bool has(const std::string& k) const { return find(k) != nullptr; }
  std::string str(const std::string& k, const std::string& def = "") const;
  double num(const std::string& k, double def = 0) const;
  int integer(const std::string& k, int def = 0) const { return (int)num(k, def); }
  bool flag(const std::string& k, bool def = false) const;
  std::vector<double> nums(const std::string& k) const;   // a block of bare numbers
  std::vector<double> numbers() const;                    // this block's bare numbers
  std::vector<std::string> words() const;                 // this block's bare values
  double asNum() const;

  // ---- writing ----
  ScriptNode& add(const std::string& k, const std::string& v);
  ScriptNode& add(const std::string& k, double v);
  ScriptNode& addBlock(const std::string& k);
  void addNums(const std::string& k, const std::vector<double>& v);
  void push(double v);
  void push(const std::string& v);
};

// Parse a whole file's text into a root block. Throws std::runtime_error on bad syntax.
ScriptNode parseScript(const std::string& text, const std::string& name = "");
ScriptNode loadScript(const std::string& path);
std::string writeScript(const ScriptNode& root);
std::string fmtNum(double v);
std::string quoteStr(const std::string& s);
