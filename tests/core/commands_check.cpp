// Host check of how a command line matches the table of core/Commands.h: tests/core/commands_check.sh
#include "core/Commands.h"
#include <cstdio>

using namespace commands;
static int failures = 0;
static void expect(bool ok, const char* what) {
  if(!ok) {
    printf("FAIL %s\n", what);
    failures++;
  }
}
static String name(const Args&) { return "name"; }
static String rest(const Args& a) { return "rest:" + a.rest; }
static String whole(const Args& a) { return "line:" + a.line; }
static String raw(const Args& a) { return "input:" + a.input; }

static const Command table[] = {
  {"forget all", Exact, name}, // before "forget" ID, which it would also match
  {"forget", Prefix, rest},
  {"chess", Family, whole},
  {"status", Exact, name},
  {"server cli", Prefix, raw},
};
static String run(const char* line, const char* input = nullptr) {
  String l = line;
  const Command* c = find(table, sizeof table / sizeof *table, l);
  return c ? commands::run(*c, l, input ? String(input) : l) : String("none");
}
static void is(const char* line, const char* want) {
  String got = run(line);
  if(got != want) printf("  \"%s\" gave \"%s\", expected \"%s\"\n", line, got.c_str(), want);
  expect(got == want, line);
}

int main() {
  is("status", "name");
  is("statusx", "none");  // Exact: the whole line
  is("status x", "none"); // Exact takes nothing after it
  is("stat", "none");
  is("", "none");
  is("forget all", "name"); // the first entry that matches
  is("forget all x", "rest:all x");
  is("forget 1a2b", "rest:1a2b");
  is("forget", "none");    // Prefix needs the space and more...
  is("forgetx 1", "none"); // ...right after the name
  is("forget  2", "rest: 2");
  is("chess", "line:chess"); // Family: the name alone...
  is("chess move e2e4", "line:chess move e2e4"); // ...or with more, the whole line to its handler
  is("chessx", "none");
  is("server cli x", "input:server cli x");
  expect(run("server cli set a ", " server cli set a ") == "input: server cli set a ", "the input as received");
  if(failures) return 1;
  printf("PASS command table matching\n");
  return 0;
}
