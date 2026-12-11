#include "Console.h"

#include <cstdio>
#include <cstring>

#include <agent/Log.h>

#include "observer/Presets.h"
#include "version.h"

namespace mm {

void Console::begin(Stream& io, SettingsStore& settings, const ConsoleHost& host) {
  io_ = &io;
  settings_ = &settings;
  host_ = host;
  len_ = 0;
  io_->printf("%s\r\n", firmwareString());
  io_->println("type 'help' for the commands");
  prompt();
}

void Console::prompt() { io_->print("> "); }

void Console::loop() {
  while (io_->available() > 0) {
    const int c = io_->read();
    if (c < 0) break;
    takeChar(static_cast<char>(c));
  }
}

bool Console::secretValueIsBeingTyped() const {
  // "set <key> " where the key is a secret - by the table, so that every secret key is redacted
  // and so is every other name of one (`wifi.pwd` is wifi.pass, Keys.cpp).
  static const char kSet[] = "set ";
  const size_t setLen = sizeof kSet - 1;
  if (len_ <= setLen || std::strncmp(line_, kSet, setLen) != 0) return false;
  char name[32];
  size_t n = 0;
  size_t i = setLen;
  for (; i < len_ && line_[i] != ' ' && n + 1 < sizeof name; i++) name[n++] = line_[i];
  name[n] = '\0';
  if (i >= len_ || line_[i] != ' ') return false;  // the key is still being typed
  const KeyDef* key = findKey(name);
  return key != nullptr && isSecret(*key);
}

void Console::takeChar(char c) {
  if (c == '\n' && lastWasCr_) {  // the LF of a CR LF
    lastWasCr_ = false;
    return;
  }
  lastWasCr_ = (c == '\r');

  if (c == '\r' || c == '\n') {
    io_->print("\r\n");
    line_[len_] = '\0';
    runLine();
    len_ = 0;
    prompt();
    return;
  }
  if (c == '\b' || c == 0x7f) {
    if (len_ > 0) {
      len_--;
      io_->print("\b \b");
    }
    return;
  }
  if (len_ >= kMaxLineLen + 2) {
    // Keep taking characters so the line ends where the terminal's does, but drop them; the
    // parser refuses the line as too long.
    len_ = kMaxLineLen + 3;
    return;
  }
  line_[len_++] = c;
  io_->print(secretValueIsBeingTyped() ? '*' : c);
}

void Console::help() {
  io_->println("commands:");
  io_->println("  set <key> <value>   store a setting; it takes effect at once");
  io_->println("  get <key>           print a setting (a secret prints set or unset)");
  io_->println("  get                 print every setting");
  io_->println("  status              identity, radio, firmware, wifi, time, server, heap");
  io_->println("  mesh                the adverts heard, and the last five with their names");
  io_->println("  server              the heartbeat and the observation batches, and the counters");
  io_->println("  jobs                the last ten jobs claimed: outcome, transactions, when");
  io_->println("  sessions            the repeater logins held: class, level, age (never a secret)");
  io_->println("  errors              every counter the heartbeat carries, and the ones beside it");
  io_->println("  reboots             why this board last restarted, and the four before that");
  io_->println("  dump                the last 4 kB of the log, oldest first");
  io_->println("  wifi                scan for networks and show the link");
  io_->println("  reboot");
  io_->println("  update              what this image is, the release keys it trusts, and this board's application slots");
  io_->printf("  update %s         add the second application slot to this board's table, then reboot\r\n", kSlotWord);
  io_->printf("  update %s <id>   fetch release <id> from the server into the other slot and judge it\r\n", kFetchWord);
  io_->printf("  update %s        switch to the image that was fetched and restart; it then has ten minutes\r\n",
              kApplyWord);
  io_->printf("  update %s         switch to whatever lies in the other slot, on trial like any other\r\n", kBackWord);
  io_->printf("  erase %s       forget every setting; the identity stays\r\n", kEraseWord);
  io_->println("  get mqtt.presets    the broker presets an mqttN.preset can name");
  io_->println("  get mqtt.status     the observer's broker slots (two on either board): state, since, published, dropped, last error");
  io_->println("  get flood.scope     the region every flood carries, its transport key and the code of an example payload");
  io_->println("  discover.scopes     the repeaters heard at zero hops, and a cycle of the scope sweep now (the report goes to the brokers)");
  io_->println("keys:");
  for (const KeyDef& k : kKeys) {
    // A key this board does not have is not listed (task p1.28-81): on a board with no panel
    // there is no `display.timeout` here, in `get`, or in the report to meshmaster.dk.
    if (!keyOnThisBoard(k)) continue;
    io_->printf("  %-18s %s\r\n", k.name, k.help);
  }
  io_->println("  wifi.pwd           another name for wifi.pass; set timezone and set bridge.source are answered, not stored");
}

void Console::presets() {
  io_->println("presets   name, broker, sign-in (set mqtt1.preset <name>, set mqtt2.preset <name>)");
  observer::describePresets(
      [](void* ctx, const char* text) { static_cast<Stream*>(ctx)->printf("%s\r\n", text); }, io_);
}

void Console::getAll() {
  char stored[kMaxValueLen + 1];
  char out[kMaxValueLen + 48];
  for (const KeyDef& k : kKeys) {
    if (!keyOnThisBoard(k)) continue;  // task p1.28-81, as in `help` above
    settings_->get(k, stored, sizeof stored);
    describeValue(k, stored, out, sizeof out);
    io_->printf("%s\r\n", out);
  }
}

void Console::runLine() {
  if (len_ > kMaxLineLen + 2) {
    io_->printf("error: line too long (%u characters at most)\r\n", static_cast<unsigned>(kMaxLineLen));
    return;
  }
  const ParseResult r = parseLine(line_);
  if (!r.ok) {
    io_->printf("error: %s\r\n", r.error);
    return;
  }
  char out[kMaxValueLen + 48];
  switch (r.command.verb) {
    case Verb::Empty:
      return;
    case Verb::Help:
      help();
      return;
    case Verb::Set:
      if (!settings_->put(*r.command.key, r.command.value)) {
        io_->printf("error: %s could not be stored in NVS\r\n", r.command.key->name);
        return;
      }
      replyForSet(*r.command.key, out, sizeof out);
      io_->printf("%s\r\n", out);
      if (host_.settingChanged) host_.settingChanged(*r.command.key);
      return;
    case Verb::Get: {
      char stored[kMaxValueLen + 1];
      settings_->get(*r.command.key, stored, sizeof stored);
      describeValue(*r.command.key, stored, out, sizeof out);
      io_->printf("%s\r\n", out);
      if (host_.keyNote) host_.keyNote(*r.command.key, *io_);
      return;
    }
    case Verb::GetAll:
      getAll();
      return;
    case Verb::Status:
      if (host_.status) host_.status(*io_);
      return;
    case Verb::Mesh:
      if (host_.mesh) host_.mesh(*io_);
      return;
    case Verb::Server:
      if (host_.server) host_.server(*io_);
      return;
    case Verb::Jobs:
      if (host_.jobs) host_.jobs(*io_);
      return;
    case Verb::Sessions:
      if (host_.sessions) host_.sessions(*io_);
      return;
    case Verb::Errors:
      if (host_.errors) host_.errors(*io_);
      return;
    case Verb::Reboots:
      if (host_.reboots) host_.reboots(*io_);
      return;
    case Verb::Dump:
      if (host_.dump) host_.dump(*io_);
      return;
    case Verb::Wifi:
      if (host_.wifi) host_.wifi(*io_);
      return;
    case Verb::Reboot:
      io_->println("rebooting");
      io_->flush();
      if (host_.reboot) host_.reboot();
      return;
    case Verb::Erase:
      if (!settings_->eraseAll()) {
        io_->println("error: NVS could not be cleared");
        return;
      }
      io_->println("ok every setting forgotten; the identity stays");
      if (host_.erased) host_.erased();
      return;
    case Verb::Note:
      io_->printf("%s\r\n", r.command.note != nullptr ? r.command.note : "");
      return;
    case Verb::Presets:
      presets();
      return;
    case Verb::MqttStatus:
      if (host_.mqttStatus) host_.mqttStatus(*io_);
      return;
    case Verb::DiscoverScopes:
      if (host_.discoverScopes) host_.discoverScopes(*io_);
      return;
    case Verb::Update:
      if (host_.update) host_.update(*io_);
      return;
    case Verb::UpdateSlot:
      if (host_.updateSlot) host_.updateSlot(*io_);
      return;
    case Verb::UpdateFetch:
      if (host_.updateFetch) host_.updateFetch(r.command.value, *io_);
      return;
    case Verb::UpdateApply:
      if (host_.updateApply) host_.updateApply(*io_);
      return;
    case Verb::UpdateBack:
      if (host_.updateBack) host_.updateBack(*io_);
      return;
  }
}

}  // namespace mm
