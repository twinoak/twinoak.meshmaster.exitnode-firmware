#include "Link.h"

#include <cstdio>

namespace mm {

void CarryingLink::use(Link* link) {
  if (link == link_) return;
  // Whatever the link that was carrying did since the last pass is still this board's.
  sample();
  link_ = link;
  seenConnects_ = 0;
  seenDrops_ = 0;
  up_ = false;
  if (link_ != nullptr) {
    // The new link's own history is its own: this board counts from here. Its pending edge goes
    // with it, because the connection that matters above is the change made just below.
    seenConnects_ = link_->connects();
    seenDrops_ = link_->drops();
    link_->takeConnectedEdge();
    up_ = link_->up();
  }
  if (up_) {
    connects_++;
    edge_ = true;
  }
}

bool CarryingLink::takeConnectedEdge() {
  const bool e = edge_;
  edge_ = false;
  return e;
}

void CarryingLink::sample() {
  if (link_ == nullptr) return;
  const uint32_t connects = link_->connects();
  const uint32_t drops = link_->drops();
  connects_ += connects - seenConnects_;
  drops_ += drops - seenDrops_;
  seenConnects_ = connects;
  seenDrops_ = drops;
  if (link_->takeConnectedEdge()) edge_ = true;
  up_ = link_->up();
}

void CarryingLink::describe(char* out, size_t cap) const {
  if (out == nullptr || cap == 0) return;
  if (link_ == nullptr) {
    std::snprintf(out, cap, "no link");
    return;
  }
  link_->describe(out, cap);
}

}  // namespace mm
