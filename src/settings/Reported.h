// This board's settings, seen and set from its page on meshmaster.dk (task p1.25-78).
//
// Task 77 gave the library a way to carry settings and taught it nothing about what one is. This
// is this firmware's provider: the board **reports its keys as `get` prints them** and **takes an
// ask as if its lines had been typed** on the console. The contract is meshmaster.dk's
// `docs/dev/exit-node-settings.md` (its D-56 and task p4.52-271); the four shapes on the wire are
// `agent/Envelopes.h` and `agent/ConfigReply.h`.
//
// Thomas, 3 December: *Wifi is purely CLI and so is the token+serverurl. Makes no sense to change
// them remotely. Safety first, no reading secrets. Write-only in case of secrets.* The three
// classes of key that says are one word a row of `Keys.h` (`KeyClass`), and the four the console
// keeps - wifi.ssid, wifi.pass, meshmaster.url, meshmaster.token - are kept by **not being
// reported at all**: the server keeps no table of keys and may set only a key a board reported, so
// the absence is the rule and not a second list that could drift.
//
// **An ask is its lines typed.** Every key goes through `findKey`, `validateValue` and
// `normalizeValue` - the console's own three - and is stored through the same store and followed by
// the same `onSettingChanged`, so a setting from the page takes effect exactly as one typed at the
// window does, and the two can never disagree about what a good value is. **All of the keys are
// checked before any is stored**, and one refusal refuses the ask whole with that key's reason in
// the console's own words, because a person who asked for three things at once wanted the three
// together.
//
// **Not in the middle of a job.** `onSettingsReply` is called from inside the heartbeat, which on
// this board can be inside a job (`heartbeatIfOverdue` in the job pump), and storing a setting
// writes NVS and then reprograms the radio, the WiFi or the brokers. So a reply only puts the ask
// down here, and `step()` - called from `loop()` beside `asked.step()`, and from nowhere inside a
// job - is what applies it, exactly as an update's ask is taken elsewhere than in the heartbeat.
//
// **The revision is the report's own hash.** Eight hex digits over every field of every reported
// key, so it moves when anything in the report moves - a `set` on the console, `erase confirm`, an
// ask applied - and at no other time, a restart included: the same table in the same state hashes
// to the same word, and the server only ever compares it as text against the report it holds.
//
// **Nothing of a secret comes back.** A secret is reported as *set* or *not set* and never by
// value, at any revision; a value an ask carried is in no log line, no result and no report, and
// the library wipes the store it arrived in the moment this provider has been handed the ask.
//
// Host-portable, and held by test/test_settings_report: the store is behind `ValueStore` (NVS on a
// board, a map in a test), the clock and the two hooks are function pointers, and the board's half
// is `src/main.cpp` and nothing else.

#pragma once

#include <stddef.h>
#include <stdint.h>

#include <agent/AgentLoop.h>
#include <agent/ConfigReply.h>
#include <agent/Envelopes.h>

#include "Keys.h"

namespace mm {
class TextOut;
}

namespace mm {
namespace settings {

// The two words meshmaster.dk answers an ask with, and the only two it takes (its
// `ExitNodeSettingsOutcomes`). They live at the two ends of the protocol and not in the library,
// which writes whichever one it is given (task p1.25-77).
extern const char kOutcomeApplied[];
extern const char kOutcomeRefused[];

// **The buffer a report is written into**, which is the one piece of RAM this feature needs sized
// from the table rather than from the contract. The largest report `mm::writeSettingsReport` can
// make of this table - every reported key with its longest value, its fallback, its help line and
// its bounds - is pinned by test/test_settings_report; this is that figure rounded up, and it is
// comfortably under the 16 384 characters meshmaster.dk will store (`mm::kMaxSettingsReportLen`).
// A result is written into the same buffer and is at most a few hundred bytes.
constexpr size_t kSettingsBodyCap = 7168;

// **The buffer a heartbeat's reply is read into** (`src/agent/AgentClient.cpp`, which is what uses
// it; the figure is here because it is this table's and a host test can reach it here). A reply
// may carry a settings ask, and an ask names keys of this table at the lengths this board reported
// for them - so a reply is no longer the few hundred bytes every other answer is. A reply that
// does not fit is a heartbeat that failed, and an exit node whose heartbeat fails reads as offline
// over a member the server is free not to send, so this is sized for the longest reply this board
// can be sent and not for the common case. test/test_settings_report does the arithmetic over the
// table rather than trusting this comment.
constexpr size_t kHeartbeatReplyCap = 6144;

// The names of the keys one ask set, as `status` and the log print them: every reported key's name
// with ", " between, which is what the longest possible ask comes to.
constexpr size_t kAppliedKeysCap = 512;

// Where the values live, as a seam: NVS on a board (`src/settings/Store.h`, which is board-only
// because `Preferences` is), a map in a test.
class ValueStore {
 public:
  virtual ~ValueStore() {}
  // The stored value into `out` (cap bytes); its length, and 0 with "" when the key is unset.
  virtual size_t get(const KeyDef& key, char* out, size_t cap) = 0;
  // Whether the key has a value, **without reading it**: what a secret is reported by, so that
  // nothing of one is ever copied out of the store to be described.
  virtual bool isSet(const KeyDef& key) = 0;
  // `value` under `key`. False when the store refused, which is not a check failing.
  virtual bool put(const KeyDef& key, const char* value) = 0;
  // Forget the key: what a key of an ask that carries no value means - *unset it*, and the board
  // runs on that key's fallback again. The console has no line for it (a `set` always carries a
  // value), and forgetting one that is not there is not a failure.
  virtual bool forget(const KeyDef& key) = 0;
};

class Reported final : public ISettingsProvider, public SettingsKeys {
 public:
  struct Seams {
    ValueStore* store = nullptr;
    // UNIX seconds, or 0 while the board has no time: what `status` says an ask was applied at.
    uint32_t (*epoch)() = nullptr;
    // The console's own `onSettingChanged`, called for each key of an applied ask in the order the
    // ask named them, so that each takes effect at once exactly as a typed `set` does.
    void (*applied)(const KeyDef& key) = nullptr;
    // What a key runs on while it is unset and the table cannot say it: `mqtt.origin`, whose
    // fallback is "MeshMaster-" and the first four characters of this board's own key. nullptr, or
    // a key with nothing to add, reports the table's fallback and no other.
    void (*runningFallback)(const KeyDef& key, char* out, size_t cap) = nullptr;
  };

  void begin(const Seams& seams);

  // After a `set` on the console and after `erase confirm`: the revision is the report's own hash,
  // so it is recomputed here and moves only if what would be reported moved. While an ask is being
  // applied this only notes that it must be done once at the end, rather than once a key.
  void changedHere();

  // Every pass of `loop()`, and **never** from inside a job: an ask a heartbeat put down is
  // applied here (the file's note above).
  void step();

  // The line `status` prints: the revision, how many keys are reported, and when settings were
  // last set from the server and which - a secret by its name only, as everything here is.
  void report(TextOut& out) const;

  const char* revision() const { return revision_; }
  // Whether an ask is in hand: taken and not yet answered, or answered with a result the server
  // has not taken. The heartbeat carries its id for exactly that long.
  bool inHand() const;

  // ---- ISettingsProvider ----
  bool describeSettings(HeartbeatSettings& out) override;
  void onSettingsReply(const SettingsReply& reply) override;
  bool reportToPost(SettingsReport& out) override;
  void onReportPosted(bool taken, bool refused) override;
  bool resultToPost(long long& id, SettingsResult& out) override;
  void onSettingsResultPosted(long long id, bool taken, bool notFound) override;

  // ---- SettingsKeys: the table, in its own order, one key at a time ----
  int count() const override;
  bool at(int i, SettingDescription& out) const override;

 private:
  enum class Ask : uint8_t {
    None = 0,   // no ask has reached this board since it started
    Pending,    // taken, and waiting for step() to apply it
    Answered,   // applied or refused; `resultWaiting_` says whether the server has heard
  };

  // The report's own hash into `revision_`, over every field of every key `at()` hands back.
  void refresh();
  // The ask that is waiting: checked whole, then stored whole, or refused with one key's reason.
  void apply();
  bool checkTheKeys(int& badAt, char* why, size_t whyCap) const;
  void refuse(const char* key, const char* why);
  void accept();

  Seams seams_;
  char revision_[9] = {0};  // eight hex digits and the NUL
  bool begun_ = false;
  bool reportWanted_ = false;
  bool applying_ = false;
  bool dirty_ = false;

  Ask ask_ = Ask::None;
  long long askId_ = 0;
  // The ask's keys, copied out of the loop's store because that store is wiped the moment
  // `onSettingsReply` returns and this ask is applied a pass of the loop later. Trivially
  // copyable on purpose (agent/ConfigReply.h), so the copy is one assignment.
  SettingsAskKeys keys_;
  bool truncated_ = false;

  bool resultWaiting_ = false;
  bool resultApplied_ = false;
  char resultRevision_[9] = {0};
  char resultKey_[kMaxSettingKeyLen + 1] = {0};
  char resultReason_[161] = {0};  // the server keeps 160 characters of it and quotes it back

  bool everApplied_ = false;
  uint32_t appliedAt_ = 0;
  int appliedCount_ = 0;
  char appliedKeys_[kAppliedKeysCap] = {0};

  // What `at()` hands back, borrowed for that one call: the writer writes each key before it asks
  // for the next (agent/Envelopes.h, SettingsKeys).
  mutable char value_[kMaxValueLen + 1] = {0};
  mutable char fallback_[kMaxValueLen + 1] = {0};
};

}  // namespace settings
}  // namespace mm
