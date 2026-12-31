class Settings {
  static high { __high != false }
  static label { high ? "ALTO" : "BAIXO" }

  static toggle() {
    __high = !high
    apply()
  }

  static apply() { Screen.quality = high ? "high" : "low" }

  static restore(value) {
    if (value == high) return
    __high = value
    apply()
  }
}
