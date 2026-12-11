#include "Parser.h"

#include <cstdio>
#include <cstring>

namespace mm {

namespace {

bool isSpace(char c) { return c == ' ' || c == '\t' || c == '\r' || c == '\n'; }

// Four, since `update` has four words to name in one refusal (task p1.16-64).
ParseResult refuse(const char* fmt, const char* a = "", const char* b = "", const char* c = "",
                   const char* d = "") {
  ParseResult r;
  r.ok = false;
  std::snprintf(r.error, sizeof r.error, fmt, a, b, c, d);
  return r;
}

ParseResult accept(Verb verb) {
  ParseResult r;
  r.ok = true;
  r.command.verb = verb;
  return r;
}

}  // namespace

ParseResult parseLine(const char* line) {
  if (line == nullptr) return accept(Verb::Empty);

  // Bound the line first, then copy it so the tokens can be cut in place.
  const size_t rawLen = std::strlen(line);
  if (rawLen > kMaxLineLen + 2) {  // + a CR LF that a terminal may append
    return refuse("line too long (%s characters at most)", "200");
  }
  char buf[kMaxLineLen + 3];
  std::memcpy(buf, line, rawLen + 1);

  for (const char* p = buf; *p; p++) {
    const unsigned char c = static_cast<unsigned char>(*p);
    if (c < 0x20 && !isSpace(*p)) return refuse("control characters are not accepted");
    if (c > 0x7e) return refuse("printable ASCII only");
  }

  // Trim both ends.
  char* start = buf;
  while (*start && isSpace(*start)) start++;
  char* end = start + std::strlen(start);
  while (end > start && isSpace(end[-1])) end--;
  *end = '\0';
  if (*start == '\0') return accept(Verb::Empty);
  if (static_cast<size_t>(end - start) > kMaxLineLen) return refuse("line too long (%s characters at most)", "200");

  // First token: the verb.
  char* verb = start;
  char* rest = verb;
  while (*rest && !isSpace(*rest)) rest++;
  if (*rest) {
    *rest++ = '\0';
    while (*rest && isSpace(*rest)) rest++;
  }
  const bool hasRest = (*rest != '\0');

  if (std::strcmp(verb, "help") == 0) {
    if (hasRest) return refuse("help takes no argument");
    return accept(Verb::Help);
  }
  if (std::strcmp(verb, "status") == 0) {
    if (hasRest) return refuse("status takes no argument");
    return accept(Verb::Status);
  }
  if (std::strcmp(verb, "mesh") == 0) {
    if (hasRest) return refuse("mesh takes no argument");
    return accept(Verb::Mesh);
  }
  if (std::strcmp(verb, "server") == 0) {
    if (hasRest) return refuse("server takes no argument");
    return accept(Verb::Server);
  }
  if (std::strcmp(verb, "jobs") == 0) {
    if (hasRest) return refuse("jobs takes no argument");
    return accept(Verb::Jobs);
  }
  if (std::strcmp(verb, "sessions") == 0) {
    if (hasRest) return refuse("sessions takes no argument");
    return accept(Verb::Sessions);
  }
  if (std::strcmp(verb, "errors") == 0) {
    if (hasRest) return refuse("errors takes no argument");
    return accept(Verb::Errors);
  }
  if (std::strcmp(verb, "reboots") == 0) {
    if (hasRest) return refuse("reboots takes no argument");
    return accept(Verb::Reboots);
  }
  if (std::strcmp(verb, "dump") == 0) {
    if (hasRest) return refuse("dump takes no argument");
    return accept(Verb::Dump);
  }
  if (std::strcmp(verb, "wifi") == 0) {
    if (hasRest) return refuse("wifi takes no argument");
    return accept(Verb::Wifi);
  }
  if (std::strcmp(verb, "reboot") == 0) {
    if (hasRest) return refuse("reboot takes no argument");
    return accept(Verb::Reboot);
  }
  if (std::strcmp(verb, "discover.scopes") == 0) {
    // The observer firmware's command, as typed there (MyMesh.cpp:1717-1720 at d664d89d: no options).
    if (hasRest) return refuse("discover.scopes takes no argument");
    return accept(Verb::DiscoverScopes);
  }
  if (std::strcmp(verb, "update") == 0) {
    // Task p1.15-57: the word alone reads the table, `update slot` writes it. Task p1.15-59 adds
    // `update fetch <id>`, task p1.15-60 `update apply` and task p1.16-64 `update back`. Nothing
    // else, so that a typo cannot become a flash write or a restart into another firmware - and
    // `update backwards` is a refusal, not a way back.
    if (!hasRest) return accept(Verb::Update);
    if (std::strcmp(rest, kSlotWord) == 0) return accept(Verb::UpdateSlot);
    if (std::strcmp(rest, kApplyWord) == 0) return accept(Verb::UpdateApply);
    if (std::strcmp(rest, kBackWord) == 0) return accept(Verb::UpdateBack);
    const size_t fetchLen = std::strlen(kFetchWord);
    if (std::strncmp(rest, kFetchWord, fetchLen) == 0 && isSpace(rest[fetchLen])) {
      const char* id = rest + fetchLen;
      while (isSpace(*id)) id++;
      if (*id == '\0') return refuse("update %s takes one release id: update %s 12", kFetchWord, kFetchWord);
      // Digits, and at most ten of them: the id goes into a path this board asks the server for,
      // so nothing else is ever built into one (src/update/Fetch.h, releaseIdIsSane).
      size_t n = 0;
      for (const char* p = id; *p != '\0'; p++, n++) {
        if (*p < '0' || *p > '9') {
          return refuse("update %s: a release id is digits, as the server's page shows it", kFetchWord);
        }
      }
      if (n > kMaxReleaseIdLen) return refuse("update %s: a release id is at most ten digits", kFetchWord);
      if (id[0] == '0') return refuse("update %s: a release id is a number from 1 up", kFetchWord);
      ParseResult r = accept(Verb::UpdateFetch);
      std::snprintf(r.command.value, sizeof r.command.value, "%s", id);
      return r;
    }
    if (std::strcmp(rest, kFetchWord) == 0) {
      return refuse("update %s takes one release id: update %s 12", kFetchWord, kFetchWord);
    }
    return refuse("update takes no argument, the word '%s', the word '%s', the word '%s', or '%s <release id>'",
                  kSlotWord, kApplyWord, kBackWord, kFetchWord);
  }
  if (std::strcmp(verb, "erase") == 0) {
    if (!hasRest) return refuse("erase forgets every setting; to do it, type: erase %s", kEraseWord);
    if (std::strcmp(rest, kEraseWord) != 0) return refuse("erase: the word is '%s'", kEraseWord);
    return accept(Verb::Erase);
  }
  if (std::strcmp(verb, "get") == 0) {
    if (!hasRest) return accept(Verb::GetAll);
    for (const char* p = rest; *p; p++) {
      if (isSpace(*p)) return refuse("get takes one key: get <key>");
    }
    if (std::strcmp(rest, "mqtt.presets") == 0) return accept(Verb::Presets);
    if (std::strcmp(rest, "mqtt.status") == 0) return accept(Verb::MqttStatus);
    const KeyDef* key = findKey(rest);
    if (key == nullptr) {
      if (const char* note = explainKey(rest)) {
        ParseResult r = accept(Verb::Note);
        r.command.note = note;
        return r;
      }
      return refuse("unknown key: %s (try 'help')", rest);
    }
    // A key this board does not have is refused by name with the reason, not called unknown
    // (task p1.28-81): `get display.timeout` on a board with no panel says so, and the same
    // sentence refuses a `set` of it (src/settings/Keys.cpp, validateValue).
    if (const char* absent = keyAbsentReason(*key)) return refuse("%s: %s", key->name, absent);
    ParseResult r = accept(Verb::Get);
    r.command.key = key;
    return r;
  }
  if (std::strcmp(verb, "set") == 0) {
    if (!hasRest) return refuse("set needs a key and a value: set <key> <value>");
    char* keyName = rest;
    char* value = keyName;
    while (*value && !isSpace(*value)) value++;
    if (*value) {
      *value++ = '\0';
      while (*value && isSpace(*value)) value++;
    }
    const KeyDef* key = findKey(keyName);
    if (key == nullptr) {
      // `set timezone CEST`, `set bridge.source rx`: the observer guide's lines this firmware has
      // nothing to store for are accepted and answered, value or no value.
      if (const char* note = explainKey(keyName)) {
        ParseResult r = accept(Verb::Note);
        r.command.note = note;
        return r;
      }
      return refuse("unknown key: %s (try 'help')", keyName);
    }
    if (*value == '\0') return refuse("set %s needs a value: set %s <value>", key->name, key->name);
    const size_t valueLen = std::strlen(value);
    if (valueLen > kMaxValueLen) return refuse("%s: the value is too long", key->name);
    ParseResult r = accept(Verb::Set);
    r.command.key = key;
    if (!validateValue(*key, value, r.error, sizeof r.error)) {
      r.ok = false;
      r.command.verb = Verb::Empty;
      r.command.key = nullptr;
      return r;
    }
    std::memcpy(r.command.value, value, valueLen);
    r.command.value[valueLen] = '\0';
    normalizeValue(*key, r.command.value);
    return r;
  }
  return refuse("unknown command: %s (try 'help')", verb);
}

}  // namespace mm
