import "logic/bars" for Bars
import "logic/teams" for Teams
import "logic/match" for Turn
import "scene/ui" for Ui
import "scene/palette" for Palette

class Hud {
  static white {
    if (__white == null) __white = Vec4.white
    return __white
  }
  static line {
    if (__line == null) __line = Vec4.new(0.62, 0.64, 0.72, 1)
    return __line
  }
  static panel {
    if (__panel == null) __panel = Vec4.new(0.01, 0.01, 0.02, 0.85)
    return __panel
  }

  static font_(size) { Font.default((Screen.height * size).floor.max(8)) }
  static x_(value) { (Screen.width * value).floor }
  static y_(value) { (Screen.height * value).floor }

  static text_(text, x, y, size, color) { Draw.text(font_(size), text, x_(x), y_(y), color) }

  static center_(text, x, y, size, color) {
    var font = font_(size)
    Draw.text(font, text, x_(x) - (font.width(text) / 2).floor, y_(y), color)
  }

  static rect_(x, y, width, height, color) { Draw.rect(x_(x), y_(y), x_(width), y_(height), color) }

  static draw(match, waiting, ports) {
    var side = Teams.of(match.player, match.teams)
    var name = Teams.tag(match.player, match.teams)
    var width = font_(0.05).width(name) / Screen.width
    rect_(0.015, 0.022, width + 0.024, 0.074, panel)
    rect_(0.015, 0.022, 0.005, 0.074, Palette.of(side))
    text_(name, 0.029, 0.025, 0.05, Palette.of(side))
    if (match.state == Turn.prepare && match.changed) {
      turn_(match, ports, Palette.of(side))
    } else if (match.aiming) {
      if (waiting) {
        wait_(match, Palette.of(side))
      } else {
        bar_(match.step, match.current, Palette.of(side))
      }
    }
  }

  static turn_(match, ports, color) {
    var shared = match.players > ports
    rect_(0.28, 0.4, 0.44, shared ? 0.19 : 0.13, panel)
    rect_(0.28, 0.4, 0.44, 0.008, color)
    center_("VEZ DE %(Teams.tag(match.player, match.teams))", 0.5, 0.42, 0.085, color)
    if (shared) center_("controle %(match.player % ports + 1)", 0.5, 0.52, 0.045, white)
  }

  static wait_(match, color) {
    rect_(0.33, 0.875, 0.34, 0.075, panel)
    center_("AGUARDE %(Teams.tag(match.player, match.teams))", 0.5, 0.882, 0.045, color)
  }

  static next(match) {
    var player = match.upcoming
    var text = "A  continuar"
    var color = white
    if (player != null && player != match.player) {
      text = "A  vez de %(Teams.tag(player, match.teams))"
      color = Palette.of(Teams.of(player, match.teams))
    }
    var width = font_(0.045).width(text) / Screen.width
    rect_(0.5 - width / 2 - 0.02, 0.875, width + 0.04, 0.075, panel)
    center_(text, 0.5, 0.882, 0.045, color)
  }

  static labels_ {
    if (__labels == null) __labels = ["POSICAO", "ANGULO", "FORCA", "EFEITO"]
    return __labels
  }

  static bar_(step, value, color) {
    var unit = Math.clamp(Bars.unit(step, value), 0, 1)
    rect_(0.31, 0.89, 0.38, 0.095, panel)
    center_(labels_[step], 0.5, 0.897, 0.03, white)
    rect_(0.33, 0.953, 0.34, 0.008, line)
    rect_(0.499, 0.944, 0.002, 0.026, line)
    rect_(0.33 + 0.34 * unit - 0.006, 0.938, 0.012, 0.038, white)
    rect_(0.33 + 0.34 * unit - 0.004, 0.941, 0.008, 0.032, color)
  }

  static pause(focus) {
    rect_(0.32, 0.27, 0.36, 0.43, Ui.panel)
    center_("PAUSA", 0.5, 0.29, 0.08, white)
    Ui.button("CONTINUAR", 0.5, 0.43, 0.28, 0.095, focus == 0)
    Ui.button("SAIR", 0.5, 0.55, 0.28, 0.095, focus == 1)
    Ui.center("A confirma     B volta", 0.5, 0.66, 0.026, Ui.dim)
  }
}
