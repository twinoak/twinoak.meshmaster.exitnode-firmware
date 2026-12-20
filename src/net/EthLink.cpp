#include "EthLink.h"

#ifdef MESHMASTER_ETH_CH390

#include <Arduino.h>
#include <ESP32_CH390.h>
#include <driver/gpio.h>
#include <esp_mac.h>
#include <esp_netif.h>

#include <cstdio>
#include <cstring>

#include <agent/Log.h>

#include "Hostname.h"

namespace mm {

namespace {

constexpr uint32_t kPollMs = 250;  // the WiFi link's own poll interval, for the same reason

// How long the driver is given to say whether there is a cable at all, before *no link* is taken
// at face value. The esp_eth driver asks the PHY for a link on a timer of
// `check_link_period_ms` - 2 000 ms, `ETH_DEFAULT_CONFIG` at the pinned ESP-IDF - started by
// `esp_eth_start()`, and the CH390's PHY driver gives auto-negotiation up to
// `autonego_timeout_ms` (4 000) before it reports one. Five seconds is past both; a board whose
// cable is plugged in therefore never joins WiFi first and drops it a moment later, and a board
// with no cable waits these five seconds once, at boot, before its WiFi starts.
constexpr uint32_t kFirstAnswerMs = 5000;

// The netif the library creates for the port: `ESP_NETIF_DEFAULT_ETH()`'s own key
// (esp_netif_defaults.h, `ESP_NETIF_INHERENT_DEFAULT_ETH`). Looking it up by key is how this file
// reads the link and the address without a handle of the library's, which keeps none public.
const char* const kEthIfKey = "ETH_DEF";

void addressText(uint32_t addr, char* out, size_t cap) {
  const uint8_t* b = reinterpret_cast<const uint8_t*>(&addr);
  std::snprintf(out, cap, "%u.%u.%u.%u", static_cast<unsigned>(b[0]), static_cast<unsigned>(b[1]),
                static_cast<unsigned>(b[2]), static_cast<unsigned>(b[3]));
}

}  // namespace

// Why the GPIO interrupt service is installed here.
//
// The library's MAC driver adds an ISR for the CH390's INT pin with `gpio_isr_handler_add`
// (esp_eth_mac_ch390_arduino.cpp), which needs `gpio_install_isr_service()` to have been called
// first and ignores the `ESP_ERR_INVALID_STATE` it gets when it has not. On the Arduino core that
// call happens at the first `attachInterrupt()`, and nothing in this firmware or in MeshCore's M7
// variant attaches one - so without the line below the ISR is never installed, the driver's
// receive task falls back to its own `ulTaskNotifyTake(..., 1000 ms)` timeout, and every inbound
// frame waits up to a second. A TLS handshake over that is minutes.
//
// `0` is the flag the Arduino core itself would pass (`ARDUINO_ISR_FLAG`, which is `0` because
// `CONFIG_ARDUINO_ISR_IRAM` is not set in sdkconfig.defaults), so a later `attachInterrupt()` gets
// exactly the service it expects and treats the `ESP_ERR_INVALID_STATE` as success, as it already
// does for a service somebody else installed.
void EthLink::begin(const char* hostname) {
  startedAt_ = millis();
  std::snprintf(hostname_, sizeof hostname_, "%s", hostname != nullptr ? hostname : "");

  // The port's own address, read and never set: the chip's, through the eFuse.
  uint8_t mac[6] = {0};
  if (esp_read_mac(mac, ESP_MAC_ETH) == ESP_OK) {
    macToText(mac, macText_, sizeof macText_);
  } else {
    std::snprintf(macText_, sizeof macText_, "unknown");
  }

  const esp_err_t isr = gpio_install_isr_service(0);
  if (isr != ESP_OK && isr != ESP_ERR_INVALID_STATE) {
    LOG_W("cable: the gpio interrupt service would not start (%d); the driver will poll", isr);
  }

  // As MeshCore configures it at the pin: the library's own defaults, with the five pins of
  // `[ThinkNode_M7_ethernet]`. Everything else is the library's - SPI host 1, which on this chip
  // is SPI2_HOST and not the SPI3 the radio's `SPIClass` took (the report of task p1.28-83 reads
  // both), 20 MHz, PHY address 1, no reset pin, and DHCP.
  ch390_config_t cfg = CH390_DEFAULT_CONFIG();
  cfg.spi_miso_gpio = ETH_MISO_PIN;
  cfg.spi_mosi_gpio = ETH_MOSI_PIN;
  cfg.spi_sck_gpio = ETH_SCLK_PIN;
  cfg.spi_cs_gpio = ETH_CS_PIN;
  cfg.int_gpio = ETH_INT_PIN;

  if (!CH390.begin(cfg)) {
    LOG_W("cable: the CH390 did not start; this board has no cable");
    return;
  }
  present_ = true;
  netif_ = esp_netif_get_handle_from_ifkey(kEthIfKey);
  if (netif_ == nullptr) {
    LOG_W("cable: the ethernet netif (%s) is not there; this board has no cable", kEthIfKey);
    present_ = false;
    return;
  }

  // The board's one name, on this link too. `esp_netif_set_hostname` under it fills the netif's
  // name, which lwIP puts in option 12 of the DHCP request; the request itself cannot go out
  // before the driver's first link check, 2 000 ms away, so this is in time.
  if (hostname_[0] != '\0' && !CH390.setHostname(hostname_)) {
    LOG_W("cable: the name %s was not taken by the ethernet netif", hostname_);
  }
  LOG_I("cable: started, mac %s, name %s", macText_, hostname_);
}

bool EthLink::settled() const {
  if (!present_) return true;  // no port, or a driver that did not start: nothing to wait for
  if (everHadALink_) return true;
  return (millis() - startedAt_) >= kFirstAnswerMs;
}

void EthLink::loop() {
  const uint32_t now = millis();
  if (now - lastPoll_ < kPollMs) return;
  lastPoll_ = now;
  sample();
}

// One reading of the netif. `esp_netif_is_netif_up` is the link: the esp_eth netif glue calls
// `esp_netif_action_connected` - which is `esp_netif_up` and then the DHCP client - on the
// driver's ETHERNET_EVENT_CONNECTED, and `esp_netif_action_disconnected` on its
// ETHERNET_EVENT_DISCONNECTED, and the Ethernet netif carries no `ESP_NETIF_FLAG_AUTOUP`
// (esp_netif_defaults.h), so it is up exactly while the PHY has a link. The address is the netif's
// own, which is DHCP's answer: nothing here calls `config()`, so the client stays started and
// there is no `eth.*` key to set an address with.
//
// The library's `linkUp()` is deliberately **not** used: it answers whether there is an address,
// not whether there is a link, and the choice needs the two apart.
void EthLink::sample() {
  if (!present_ || netif_ == nullptr) return;
  esp_netif_t* const netif = static_cast<esp_netif_t*>(netif_);

  const bool link = esp_netif_is_netif_up(netif);
  uint32_t addr = 0;
  if (link) {
    esp_netif_ip_info_t info;
    std::memset(&info, 0, sizeof info);
    if (esp_netif_get_ip_info(netif, &info) == ESP_OK) addr = info.ip.addr;
  }
  const bool has = addr != 0;
  const bool wasUp = linkUp_ && hasAddress_;
  const bool isUp = link && has;

  if (link && !linkUp_) LOG_I("cable: link up, %d Mbit/s %s duplex", CH390.linkSpeed(), CH390.fullDuplex() ? "full" : "half");
  if (!link && linkUp_) {
    linkLosses_++;
    LOG_W("cable: link dropped");
  }
  if (link && has && !hasAddress_) {
    char text[20];
    addressText(addr, text, sizeof text);
    LOG_I("cable: %s", text);
  }
  if (link && !has && hasAddress_) {
    addressLosses_++;
    LOG_W("cable: the address was lost with the link still up");
  }

  linkUp_ = link;
  hasAddress_ = has;
  address_ = addr;
  if (link) everHadALink_ = true;

  if (isUp && !wasUp) {
    connects_++;
    edge_ = true;
  } else if (!isUp && wasUp) {
    drops_++;
  }
}

bool EthLink::takeConnectedEdge() {
  const bool e = edge_;
  edge_ = false;
  return e;
}

void EthLink::describe(char* out, size_t cap) const {
  if (out == nullptr || cap == 0) return;
  out[0] = '\0';
  int n = 0;
  if (!present_) {
    n = std::snprintf(out, cap, "not found (the CH390 did not start)");
  } else if (!linkUp_) {
    n = std::snprintf(out, cap, "no cable (%lu connects, %lu drops)", static_cast<unsigned long>(connects_),
                      static_cast<unsigned long>(drops_));
  } else if (!hasAddress_) {
    n = std::snprintf(out, cap, "cable, %d Mbit/s %s duplex, waiting for an address (%lu connects, %lu drops)",
                      CH390.linkSpeed(), CH390.fullDuplex() ? "full" : "half", static_cast<unsigned long>(connects_),
                      static_cast<unsigned long>(drops_));
  } else {
    char text[20];
    addressText(address_, text, sizeof text);
    n = std::snprintf(out, cap, "connected, %d Mbit/s %s duplex, %s (%lu connects, %lu drops)", CH390.linkSpeed(),
                      CH390.fullDuplex() ? "full" : "half", text, static_cast<unsigned long>(connects_),
                      static_cast<unsigned long>(drops_));
  }
  // The address and the name on every state's line, as the `wifi` line has carried them since
  // task p1.22-74: the line is read exactly when the link is down and a person is about to go and
  // reserve an address in their router. The cable's address is its own and not the station's.
  if (n > 0 && static_cast<size_t>(n) < cap) {
    std::snprintf(out + n, cap - static_cast<size_t>(n), ", mac %s, name %s", macText_, hostname_);
  }
}

}  // namespace mm

#endif  // MESHMASTER_ETH_CH390
