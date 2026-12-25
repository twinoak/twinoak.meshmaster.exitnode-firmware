// The ThinkNode M7's radio class: MeshCore's CustomLR1110, receiving with the CRC-error and
// header-error interrupts enabled.
//
// Why. MeshCore's CustomLR1110::startReceive() (src/helpers/radiolib/CustomLR1110.h at the pin)
// asks RadioLib for RADIOLIB_IRQ_RX_DEFAULT_MASK, which is RX_DONE alone, and RadioLib 7.8.1's
// LR11x0 programs SetDioIrqParams with `irqFlags & irqMask` (LR11x0.cpp, the staged Rx mode) - so
// the only interrupt the LR1110 is asked for is RX_DONE. LR11x0::readData() then decides whether
// a frame failed its payload CRC by reading CRC_ERR from the IRQ status. If the chip only flags
// the interrupts it was asked for - which is how the SX126x behaves (RadioLib #80/#81, 2019) - a
// CRC failure is never seen, and the frame is handed to the mesh as good.
//
// An observer M7 shows the symptom. 13.5 hours of one (DK_7451_Sunds_OBS, 0.7.13, MeshCore
// v1.19.0-a292187), captured from its MQTT feed: every advert received at an SNR of -12 dB or
// better verifies (350 of 350), every advert below -12 dB fails its Ed25519 signature (16 of 16,
// all between -12.2 and -14.2 dB). 14 of the 16 are damaged copies - 7 to 66 bytes of the advert
// wrong, path differences from other relays not counted - of an advert the same node heard intact
// within seconds; in two of them the path-length byte itself is damaged, so the observer
// publishes advert bytes as hops. A 16-bit CRC passes a damaged frame about once in 65 536 times,
// which is why the mask is the suspect - an inference, not yet confirmed on hardware. The
// upstream no-CRC-header fix (c79500e6, in v1.19.0) is in that image and does not catch these:
// their header says the CRC is there. (Evidence: meshcore-dev/MeshCore#4122.)
//
// What. The same startReceive() as upstream's, with CRC_ERR and HEADER_ERR added to the mask, so
// that `flags & mask` enables them. Both end a reception, so the extra DIO edge lands where
// RX_DONE would: recvRaw() reads, LR11x0::readData() returns RADIOLIB_ERR_CRC_MISMATCH, the frame
// is dropped and counted in n_recv_errors, and Rx restarts. PREAMBLE_DETECTED and HEADER_VALID
// are deliberately not added: they fire in the middle of a packet, and an interrupt then would
// make recvRaw() read a frame that is not finished.
//
// How it reaches the variant. variants/thinknode_m7/target.cpp declares `RADIO_CLASS radio`, and
// RADIO_CLASS is a build flag ([env:thinknode_m7]), so this class is selected by a line rather
// than by editing a file of upstream's. target.cpp includes nothing of ours, so [env:thinknode_m7]
// force-includes this header with -include; the guard below makes it nothing in a C file, and
// in any translation unit that cannot see MeshCore's headers (a third-party library's), and the
// system_header pragma keeps -Werror about our code, as src/mesh/MeshCoreHeaders.h does.
//
// When to remove it. When MeshCore's own CustomLR1110 enables these interrupts (or RadioLib's
// LR11x0 stops masking the flags with the mask), and the pin moves past it: drop the -include and
// set RADIO_CLASS back to CustomLR1110.

// Also (MeshCore#4122, for testing): isReceiving() restarts Rx itself when it finds a header error,
// instead of clearing the flag before getPacketLength()'s standby can see it. See the method below.
// The 0.7.15 capture from the same observer (42 h) showed #114's interrupt mask alone did not stop
// the damaged frames: 12 of 14 adverts below -12 dB still failed their signature. This tests the
// header-error recovery on top of it. Remove with the rest when the pin carries #4122.

// Also (for testing): the "header says no CRC" check is made before the Rx buffer and IRQ state
// are cleared. MeshCore's c79500e6 (in v1.19.0) asks CustomLR1110Wrapper::lastRxHadCRC() from
// RadioLibWrapper::recvRaw() *after* LR11x0::readData() has run, and readData() has by then
// cleared the Rx buffer and every IRQ flag (RadioLib 7.8.1, LR11x0.cpp:473-478). The LR1110 is
// in continuous Rx all the while, and its GetLoRaRxHeaderInfos (0x0230) answers for the *last*
// header it decoded. If that answer is no longer this frame's by the time it is asked - another
// header started, or the chip does not keep it across the clears - a frame whose damaged header
// says "no CRC" is never CRC-checked and is passed to the mesh as good. The SX1262 reads the
// same bit straight from a register, which may be why the Heltecs do not show the symptom. This
// is a hypothesis, not a finding: 0.7.15 (#114) and 0.7.17/0.7.19 (#114 + #4122) still publish
// damaged weak frames from the same observer (meshcore-dev/MeshCore#4122).
//
// What. readData() below asks for the header info *before* LR11x0::readData() and again after
// it, and drops the frame (RADIOLIB_ERR_LORA_HEADER_DAMAGED, so recvRaw() counts it in
// n_recv_errors as c79500e6 does) when the early answer says no CRC. Two counters go to the
// observer's status message so the field can tell whether this matters:
//
//   recv_no_crc         frames dropped because the early answer said their header had no CRC
//   recv_no_crc_late    of those, how many the upstream after-read check would have let through
//                       (the late answer said "CRC"), i.e. frames that reached MQTT before
//
// recv_no_crc_late rising while the false neighbours fall supports the hypothesis; staying at 0
// rules it out. Remove with the rest when the pin carries an upstream fix for it.

#pragma once

#pragma GCC system_header

#if defined(__cplusplus) && defined(__has_include)
#if __has_include(<helpers/radiolib/CustomLR1110.h>)

#include <RadioLib.h>
#include <helpers/radiolib/CustomLR1110.h>
#include <helpers/radiolib/CustomLR1110Wrapper.h>

class CrcCheckedLR1110 : public CustomLR1110 {
public:
  CrcCheckedLR1110(Module* mod) : CustomLR1110(mod) { }

  using LR1110::readData;

  // See "Also (for testing)" above. A header-info query that fails leaves the frame to the
  // upstream path as it was, uncounted.
  int16_t readData(uint8_t* data, size_t len) override {
    bool crcBefore = true;
    const bool known = getLoRaRxHeaderInfo(NULL, &crcBefore) == RADIOLIB_ERR_NONE;
    const int16_t state = LR1110::readData(data, len);
    if (state != RADIOLIB_ERR_NONE || !known || crcBefore) return state;
    bool crcAfter = false;
    const bool knownAfter = getLoRaRxHeaderInfo(NULL, &crcAfter) == RADIOLIB_ERR_NONE;
    _noCrc++;
    if (knownAfter && crcAfter) _noCrcLate++;
    MESH_DEBUG_PRINTLN("LR1110: header says no CRC (read before clear), dropped; after clear it said %s",
                       knownAfter ? (crcAfter ? "CRC" : "no CRC") : "?");
    return RADIOLIB_ERR_LORA_HEADER_DAMAGED;
  }

  uint32_t noCrcDrops() const { return _noCrc; }
  uint32_t noCrcLateDrops() const { return _noCrcLate; }

  int16_t startReceive() override {
    return LR1110::startReceive(RADIOLIB_LR11X0_RX_TIMEOUT_INF,
                                RADIOLIB_IRQ_RX_DEFAULT_FLAGS | (1UL << RADIOLIB_IRQ_PREAMBLE_DETECTED),
                                RADIOLIB_IRQ_RX_DEFAULT_MASK | (1UL << RADIOLIB_IRQ_CRC_ERR) | (1UL << RADIOLIB_IRQ_HEADER_ERR),
                                0);
  }

  // MeshCore#4122, ported for testing on the M7. CustomLR1110::isReceiving() clears HEADER_ERR when
  // it sees it, and CustomLR1110::getPacketLength() only puts the radio in standby after a header
  // error if that flag is still set - the standby that guards against the Rx buffer being left
  // shifted. So when the poll gets there first, reset the radio here instead: standby() and restart
  // Rx. startReceive() clears the IRQ state, so the upstream poll below then sees nothing and resets
  // its own activity tracking, which is what #4122's version does in the same branch.
  //
  // Not virtual upstream (CustomLR1110Wrapper calls it through a CustomLR1110*), which is why the
  // wrapper below exists.
  bool isReceiving() {
    if (getIrqStatus() & RADIOLIB_LR11X0_IRQ_HEADER_ERR) {
      MESH_DEBUG_PRINTLN("LR1110: header err while polling, restarting rx");
      clearIrqState(RADIOLIB_LR11X0_IRQ_PREAMBLE_DETECTED | RADIOLIB_LR11X0_IRQ_SYNC_WORD_HEADER_VALID | RADIOLIB_LR11X0_IRQ_HEADER_ERR);
      standby();
      startReceive();
    }
    return CustomLR1110::isReceiving();
  }

private:
  uint32_t _noCrc = 0;
  uint32_t _noCrcLate = 0;
};

// CustomLR1110Wrapper calling CrcCheckedLR1110::isReceiving() rather than CustomLR1110's, selected
// for [env:thinknode_m7] by WRAPPER_CLASS. Nothing else differs.
class CrcCheckedLR1110Wrapper : public CustomLR1110Wrapper {
public:
  CrcCheckedLR1110Wrapper(CrcCheckedLR1110& radio, mesh::MainBoard& board) : CustomLR1110Wrapper(radio, board) { }

  bool isReceivingPacket() override {
    return ((CrcCheckedLR1110 *)_radio)->isReceiving();
  }

  // The two counters above, for src/main.cpp's fillBoardStats.
  uint32_t getPacketsRecvNoCrc() const { return ((CrcCheckedLR1110 *)_radio)->noCrcDrops(); }
  uint32_t getPacketsRecvNoCrcLate() const { return ((CrcCheckedLR1110 *)_radio)->noCrcLateDrops(); }
};

#define MESHMASTER_LR1110_NO_CRC_COUNTERS 1

#endif
#endif
