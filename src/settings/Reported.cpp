#include "Reported.h"

#include <cstdio>
#include <cstring>

#include <agent/Log.h>
#include <agent/TextOut.h>

namespace mm {
namespace settings {

const char kOutcomeApplied[] = "applied";
const char kOutcomeRefused[] = "refused";

namespace {

// FNV-1a over the report, field by field. The revision is opaque to the server and never compared
// for order (the contract's §2), so what matters of it is only that it moves when the report moves
// and stands still - across a restart included - when the report does.
constexpr uint32_t kHashSeed = 2166136261u;

void hashByte(uint32_t& h, uint8_t b) {
  h ^= b;
  h *= 16777619u;
}

// A marker of its own for *absent*, so that an absent member and an empty string are two things.
void hashText(uint32_t& h, const char* text) {
  if (text == nullptr) {
    hashByte(h, 0xFFu);
    return;
  }
  hashByte(h, 0x01u);
  for (const char* p = text; *p != '\0'; p++) hashByte(h, static_cast<uint8_t>(*p));
}

void hashNumber(uint32_t& h, bool has, double v) {
  if (!has) {
    hashByte(h, 0xFEu);
    return;
  }
  char text[40];
  std::snprintf(text, sizeof text, "%.17g", v);
  hashText(h, text);
}

void hashCount(uint32_t& h, bool has, int v) {
  if (!has) {
    hashByte(h, 0xFDu);
    return;
  }
  char text[16];
  std::snprintf(text, sizeof text, "%d", v);
  hashText(h, text);
}

}  // namespace

void Reported::begin(const Seams& seams) {
  seams_ = seams;
  begun_ = seams_.store != nullptr;
  refresh();
  if (!begun_) {
    LOG_E("settings: no store, so nothing is reported to meshmaster.dk and no ask is taken");
    return;
  }
  LOG_I("settings: %d key(s) reported to meshmaster.dk at revision %s; wifi and the server's "
        "address and token are the console's",
        count(), revision_);
}

void Reported::changedHere() {
  if (applying_) {
    // One refresh at the end of the ask rather than one a key: the hash reads the whole table.
    dirty_ = true;
    return;
  }
  refresh();
}

bool Reported::inHand() const { return ask_ == Ask::Pending || (ask_ == Ask::Answered && resultWaiting_); }

// ---- the report ------------------------------------------------------------------------------

int Reported::count() const { return reportedKeyCount(); }

bool Reported::at(int i, SettingDescription& out) const {
  const KeyDef* key = reportedKeyAt(i);
  if (key == nullptr || seams_.store == nullptr) return false;
  out = SettingDescription();
  out.key = key->name;
  out.kind = contractKind(*key);
  if (isSecret(*key)) {
    // *Set* or *not set*, and nothing of it: the value is not even read out of the store, so no
    // copy of one is made to describe it (the contract's §6, and the rails in README.md).
    out.hasSet = true;
    out.set = seams_.store->isSet(*key);
  } else {
    value_[0] = '\0';
    seams_.store->get(*key, value_, sizeof value_);
    out.value = reportedValue(*key, value_);
  }
  // What the key runs on while it is unset. The table says it for all but `mqtt.origin`, whose
  // fallback is made from this board's own key, so the board is asked and the table is the answer
  // where it has none.
  fallback_[0] = '\0';
  if (seams_.runningFallback != nullptr) seams_.runningFallback(*key, fallback_, sizeof fallback_);
  out.fallback = fallback_[0] != '\0' ? fallback_ : key->fallback;
  out.help = key->help;
  if (keyHasRange(*key)) {
    out.hasMin = true;
    out.min = reportedNumber(key->min);
    out.hasMax = true;
    out.max = reportedNumber(key->max);
  }
  if (keyHasLengths(*key)) {
    out.hasMinLength = true;
    out.minLength = key->minLen;
    out.hasMaxLength = true;
    out.maxLength = key->maxLen;
  }
  out.choices = keyChoices(*key, out.choiceCount);
  return true;
}

void Reported::refresh() {
  uint32_t h = kHashSeed;
  const int n = count();
  for (int i = 0; i < n; i++) {
    SettingDescription d;
    if (!at(i, d)) break;
    hashText(h, d.key);
    hashText(h, d.kind);
    hashText(h, d.value);
    hashByte(h, d.hasSet ? (d.set ? 0x02u : 0x03u) : 0x04u);
    hashText(h, d.fallback);
    hashText(h, d.help);
    hashNumber(h, d.hasMin, d.min);
    hashNumber(h, d.hasMax, d.max);
    hashCount(h, d.hasMinLength, d.minLength);
    hashCount(h, d.hasMaxLength, d.maxLength);
    for (int c = 0; c < d.choiceCount; c++) hashText(h, d.choices[c]);
  }
  std::snprintf(revision_, sizeof revision_, "%08lx", static_cast<unsigned long>(h));
}

bool Reported::reportToPost(SettingsReport& out) {
  if (!begun_ || !reportWanted_) return false;
  out.revision = revision_;
  out.keys = this;
  return true;
}

void Reported::onReportPosted(bool taken, bool refused) {
  if (taken) {
    reportWanted_ = false;
    LOG_I("settings: the report of revision %s was taken (%d keys)", revision_, count());
    return;
  }
  if (refused) {
    // The server named a field and stored nothing, and the same bytes again would earn the same
    // answer - so this is not posted again, and nothing of this board's table is on its page until
    // the firmware that writes a report it will take is flashed.
    reportWanted_ = false;
    LOG_E("settings: meshmaster.dk would not store the report of revision %s; its settings tab "
          "shows this board nothing until a firmware whose report it takes is flashed",
          revision_);
    return;
  }
  LOG_W("settings: the report of revision %s did not go out; it goes again at the next heartbeat", revision_);
}

// ---- the heartbeat's member, and the ask in its reply ----------------------------------------

bool Reported::describeSettings(HeartbeatSettings& out) {
  if (!begun_) return false;
  out.revision = revision_;
  out.hasAsk = inHand();
  out.id = askId_;
  return true;
}

void Reported::onSettingsReply(const SettingsReply& reply) {
  if (reply.report) reportWanted_ = true;
  if (!reply.hasAsk) return;
  // **An ask is taken once.** The server hands over every ask that has not ended, at every
  // heartbeat, so the same id again is nothing new - whether it is still waiting for `step()`, or
  // was applied and its result is on its way. A different id is a new ask, which the server only
  // makes once the one before it has ended.
  if (ask_ != Ask::None && reply.ask.id == askId_) return;
  askId_ = reply.ask.id;
  truncated_ = reply.ask.truncated;
  keys_.wipe();
  if (reply.ask.keys != nullptr) {
    keys_ = *reply.ask.keys;
  } else {
    truncated_ = true;
  }
  ask_ = Ask::Pending;
  resultWaiting_ = false;
  // The count and nothing of a value: this line is written before anything has been checked, and
  // a value of an ask is a secret's as far as any line of this firmware is concerned.
  LOG_I("settings: meshmaster.dk asks for %d key(s) (ask %lld)%s", keys_.count, askId_,
        truncated_ ? ", and the ask is larger than one reply can carry" : "");
}

bool Reported::resultToPost(long long& id, SettingsResult& out) {
  if (!resultWaiting_) return false;
  id = askId_;
  out.outcome = resultApplied_ ? kOutcomeApplied : kOutcomeRefused;
  // A real `applied` carries the revision and neither the key nor the reason; a real `refused`
  // carries those two and no revision, because nothing was stored (the contract's §1).
  out.revision = resultApplied_ ? resultRevision_ : nullptr;
  out.key = (!resultApplied_ && resultKey_[0] != '\0') ? resultKey_ : nullptr;
  out.reason = (!resultApplied_ && resultReason_[0] != '\0') ? resultReason_ : nullptr;
  return true;
}

void Reported::onSettingsResultPosted(long long id, bool taken, bool notFound) {
  if (id != askId_) return;
  if (taken || notFound) {
    resultWaiting_ = false;
    LOG_I("settings: the result of the ask %lld %s", id,
          taken ? "was taken" : "names an ask meshmaster.dk does not know");
    return;
  }
  LOG_W("settings: the result of the ask %lld did not go out; it goes again at the next heartbeat", id);
}

// ---- the ask, applied from the loop ----------------------------------------------------------

void Reported::step() {
  if (ask_ != Ask::Pending) return;
  apply();
}

bool Reported::checkTheKeys(int& badAt, char* why, size_t whyCap) const {
  for (int i = 0; i < keys_.count; i++) {
    badAt = i;
    const char* name = keys_.key(i);
    const KeyDef* key = findKey(name);
    if (key == nullptr) {
      std::snprintf(why, whyCap, "%.64s: this board has no such key", name == nullptr ? "" : name);
      return false;
    }
    if (!isReported(*key)) {
      // The one rule that keeps WiFi, the server's address and the token the console's: this board
      // does not report them, so the server should never have sent one - and it is refused here as
      // well, by name, because a rule with a check behind it is a rule.
      std::snprintf(why, whyCap, "%s: the console's own, set with a cable and never from here", key->name);
      return false;
    }
    // And a key this board does not have at all (task p1.28-81): it is in no report, so the
    // server cannot have been told of it - and an ask that names one all the same is refused by
    // name here, including an ask that would *unset* it, which validateValue below never sees.
    if (const char* absent = keyAbsentReason(*key)) {
      std::snprintf(why, whyCap, "%s: %s", key->name, absent);
      return false;
    }
    const char* value = keys_.value(i);
    // **An absent value is *unset it***, and fits every key: what a key with nothing stored does
    // is this board's own business (the contract's §4).
    if (value == nullptr) continue;
    // The console's own check, with the console's own words for a refusal.
    if (!validateValue(*key, value, why, whyCap)) return false;
  }
  badAt = -1;
  return true;
}

void Reported::refuse(const char* key, const char* why) {
  resultApplied_ = false;
  resultRevision_[0] = '\0';
  std::snprintf(resultKey_, sizeof resultKey_, "%s", key == nullptr ? "" : key);
  std::snprintf(resultReason_, sizeof resultReason_, "%s", why == nullptr ? "" : why);
  LOG_W("settings: the ask %lld is refused at %s: %s", askId_, resultKey_, resultReason_);
}

void Reported::accept() {
  appliedKeys_[0] = '\0';
  appliedCount_ = 0;
  size_t at = 0;
  for (int i = 0; i < keys_.count; i++) {
    const char* name = keys_.key(i);
    const KeyDef* key = findKey(name);
    if (key == nullptr) continue;  // checkTheKeys refused every one of those before we got here
    const char* value = keys_.value(i);
    bool stored = false;
    if (value == nullptr) {
      stored = seams_.store->forget(*key);
    } else {
      // Normalised as the parser normalises a typed value, in a buffer of the size the parser's
      // own Command carries: an Iata uppercased, a region's leading # dropped, a position rewritten
      // as whole microdegrees.
      char buf[kMaxValueLen + 1];
      std::snprintf(buf, sizeof buf, "%s", value);
      normalizeValue(*key, buf);
      stored = seams_.store->put(*key, buf);
    }
    if (!stored) {
      // A store that refused is not a check that failed, so there is nothing the check could have
      // caught: say what the console would have said, refuse the ask, and let the report that goes
      // out next say what every key actually holds now.
      char why[161];
      std::snprintf(why, sizeof why, "%s: could not be stored on this board", key->name);
      if (appliedCount_ > 0) {
        everApplied_ = true;
        appliedAt_ = seams_.epoch != nullptr ? seams_.epoch() : 0;
      }
      refuse(name, why);
      return;
    }
    // Stored, and then the console's own `onSettingChanged`, so it takes effect at once exactly as
    // a typed `set` does.
    if (seams_.applied != nullptr) seams_.applied(*key);
    const int n = std::snprintf(appliedKeys_ + at, sizeof appliedKeys_ - at, "%s%s", at == 0 ? "" : ", ", key->name);
    if (n > 0 && at + static_cast<size_t>(n) < sizeof appliedKeys_) at += static_cast<size_t>(n);
    appliedCount_++;
  }
  everApplied_ = true;
  appliedAt_ = seams_.epoch != nullptr ? seams_.epoch() : 0;
  resultApplied_ = true;
  resultKey_[0] = '\0';
  resultReason_[0] = '\0';
  refresh();
  std::snprintf(resultRevision_, sizeof resultRevision_, "%s", revision_);
  dirty_ = false;
  LOG_I("settings: set from meshmaster.dk: %s (ask %lld, revision %s)", appliedKeys_, askId_, revision_);
}

void Reported::apply() {
  applying_ = true;
  if (!begun_) {
    refuse("", "this board has no settings store");
  } else if (truncated_) {
    // **All of it or none**: the keys that arrived are not the ask, so there is nothing here to
    // apply in part. The reason is written for a person to read at the key on the page.
    refuse(keys_.count > 0 ? keys_.key(0) : "",
           "the ask is larger than this board can read in one reply; ask for fewer keys at a time");
  } else if (keys_.count <= 0) {
    refuse("", "the ask named no key this board could read");
  } else {
    int bad = -1;
    char why[161];
    why[0] = '\0';
    if (checkTheKeys(bad, why, sizeof why)) {
      accept();
    } else {
      refuse(bad >= 0 ? keys_.key(bad) : "", why);
    }
  }
  applying_ = false;
  if (dirty_) {
    dirty_ = false;
    refresh();
  }
  // Nothing of the ask is kept once it has been answered: a value of it is a secret as far as this
  // provider knows, and the store it was copied into is overwritten here.
  keys_.wipe();
  truncated_ = false;
  ask_ = Ask::Answered;
  resultWaiting_ = true;
}

// ---- what the console shows -------------------------------------------------------------------

void Reported::report(TextOut& out) const {
  if (!begun_) {
    out.println("settings  no store: nothing is reported to meshmaster.dk and no ask is taken");
    return;
  }
  out.printf("settings  revision %s, %d keys reported; wifi, the server's address and the token are "
             "this console's\r\n",
             revision_, count());
  if (ask_ == Ask::Pending) {
    out.printf("          meshmaster.dk's ask %lld is in hand, and is applied at the next pass of the loop\r\n",
               askId_);
  }
  if (!everApplied_) {
    out.println("          nothing has been set from meshmaster.dk since this board started");
  } else {
    // The names and never a value, so a secret is here by its name alone.
    char when[32];
    if (appliedAt_ != 0) {
      const uint32_t secondsOfDay = appliedAt_ % 86400u;
      std::snprintf(when, sizeof when, "at %02lu:%02lu:%02lu", static_cast<unsigned long>(secondsOfDay / 3600u),
                    static_cast<unsigned long>((secondsOfDay % 3600u) / 60u),
                    static_cast<unsigned long>(secondsOfDay % 60u));
    } else {
      std::snprintf(when, sizeof when, "before the clock was set");
    }
    out.printf("          set from meshmaster.dk %s: %d key(s), %s\r\n", when, appliedCount_, appliedKeys_);
  }
  if (resultWaiting_) {
    out.printf("          the ask %lld was %s and the result has not been taken yet\r\n", askId_,
               resultApplied_ ? kOutcomeApplied : kOutcomeRefused);
  }
  if (!resultApplied_ && resultReason_[0] != '\0') {
    out.printf("          the last refusal: %s\r\n", resultReason_);
  }
}

}  // namespace settings
}  // namespace mm
