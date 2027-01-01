import "config/tuning" for Tuning

class Settings {
  static low { 0 }
  static medium { 1 }
  static high { 2 }

  static level { __level == null ? (Musa.deviceName == "dreamcast" ? low : high) : __level }
  static label { I18n.t(["LOW", "MEDIUM", "HIGH"][level]) }

  static detail { level == high }
  static effects { level > low }
  static screenTicks { level > low ? Tuning.screenTicks : Tuning.screenTicks * 3 }

  static step(move) {
    restore((level + move + 3) % 3)
  }

  static apply() { Screen.quality = detail ? "high" : "low" }

  static restore(value) {
    __level = value
    apply()
  }
}
