// MeshCore's UI flavour, for a firmware that has a screen of its own.
//
// companion-v1.19.0 moved the four UI flavours out of the companion example's tree and into
// MeshCore's own src/ - examples/companion_radio/ui-new -> src/helpers/ui/companion-new,
// ui-orig -> companion-orig, plus companion-tiny and server (the repeater's, the room server's
// and the sensor's). With that move every variant's target.h began to
//
//     #ifdef DISPLAY_CLASS
//       #include <UITask.h>   // needs -I(nclude) path setting
//       ...
//       extern UITask ui_task;
//     #endif
//
// and the variant's own target.cpp began to define that object. Which flavour a build gets is
// decided by one -I, and this directory is this firmware's answer: **none of them**.
//
// The exit node's screen is src/ui/Oled.cpp and has been since task p1.3-08. It is not one of
// upstream's flavours, it is not a status screen of MeshCore's, and no UITask of upstream's was
// ever in this image - at companion-v1.18.0 the variant did not ask for one. Linking one in now
// would put a second owner of the panel and a second reader of `user_btn` in the image, and
// change what a person sees on the board, for a bump that is meant to change nothing. So
// `ui_task` is an object of the class below: it is constructed with whatever the variant hands it,
// it is never begun and never looped, and it is the whole of upstream's UI that this image
// carries.
//
// What holds this honest is tools/pio/meshcore_ui_flavour.py, which fails the build if any
// source of MeshCore's own src/ ever mentions `ui_task` - that is the day the object stops being
// the application's business and this header stops being a safe answer. Today nothing does;
// only the examples and the variants do, and the variants only define it.
//
// docs/upstream.md lists this file among the places a pin bump re-reads.

#pragma once

class UITask {
public:
  // The variants construct it with the board alone (the companion flavours) or with the board and
  // the panel (the server flavour), and a later MeshCore may hand it something else again. A
  // forwarding constructor takes any of those without naming - and so without transcribing - a
  // single type of upstream's, and keeps the object empty.
  template <typename... Args>
  explicit UITask(Args&&...) {}
};
