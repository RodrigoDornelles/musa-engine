import "logic/teams" for Teams

class Lang {
  static load() {
    if (__loaded) return
    I18n.load("i18n")
    __loaded = true
  }

  static codes_ {
    var out = [null]
    out.addAll(I18n.languages)
    return out
  }

  static forced { __forced }

  static force(code) {
    __forced = code
    I18n.language = code
    Teams.forget()
  }

  static step(move) {
    var list = codes_
    var at = list.indexOf(__forced)
    force(list[(at + move + list.count) % list.count])
  }

  static label { __forced == null ? I18n.t("AUTOMATIC") : I18n.name(__forced) }
}
