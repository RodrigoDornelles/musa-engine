import "config/tuning" for Tuning

class Settings {
  static veryLow { 0 }
  static low { 1 }
  static medium { 2 }
  static high { 3 }

  static level { __level == null ? high : __level }
  static label { I18n.t(["VERY LOW", "LOW", "MEDIUM", "HIGH"][level]) }

  static detail { level == high }
  static effects { level > low }
  static flat { level == veryLow }
  static screenTicks { level > low ? Tuning.screenTicks : Tuning.screenTicks * 3 }

  static step(move) {
    restore((level + move + 4) % 4)
  }

  static apply() { Screen.quality = detail ? "high" : "low" }

  static restore(value) {
    __level = value
    apply()
  }
}
