import "config/fonts" for Fonts
import "logic/bars" for Bars
import "logic/score" for Score
import "config/tuning" for Tuning
import "logic/teams" for Teams
import "logic/match" for Turn
import "scene/ui" for Ui
import "config/palette" for Palette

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

  static hint {
    if (__hint == null) __hint = Vec4.new(0.82, 0.8, 0.86, 1)
    return __hint
  }
  static zone {
    if (__zone == null) __zone = Vec4.new(0.2, 0.2, 0.26, 1)
    return __zone
  }

  static font_(size) { Fonts.get((Screen.height * size).floor.max(8)) }
  static x_(value) { (Screen.width * value).floor }
  static y_(value) { (Screen.height * value).floor }

  static text_(text, x, y, size, color) { Draw.text(font_(size), text, x_(x), y_(y), color) }

  static center_(text, x, y, size, color) {
    var font = font_(size)
    Draw.text(font, text, x_(x) - (font.width(text) / 2).floor, y_(y), color)
  }

  static right_(text, x, y, size, color) {
    var font = font_(size)
    Draw.text(font, text, x_(x) - font.width(text).floor, y_(y), color)
  }

  static rect_(x, y, width, height, color) { Draw.rect(x_(x), y_(y), x_(width), y_(height), color) }

  static draw(match, waiting, ports) {
    var side = Teams.of(match.player, match.teams)
    var name = Teams.tag(match.player, match.teams)
    var width = font_(0.05).width(name) / Screen.width
    rect_(0.05, 0.05, width + 0.024, 0.074, panel)
    rect_(0.05, 0.05, 0.005, 0.074, Palette.of(side))
    text_(name, 0.064, 0.053, 0.05, Palette.of(side))
    if (match.state == Turn.prepare && match.changed) {
      turn_(match, ports, Palette.of(side))
    } else if (match.aiming) {
      if (waiting) {
        wait_(match, Palette.of(side))
      } else {
        bar_(match, match.step, Bars.unit(match.step, match.current), Palette.of(side))
      }
    } else if (match.state == Turn.rolling && match.since < litTicks_ && !waiting) {
      bar_(match, 3, Bars.unit(3, match.locked(3)), Palette.of(side))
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
    if (__labels == null) __labels = ["POSIÇÃO", "ÂNGULO", "FORÇA", "EFEITO"]
    return __labels
  }

  static litTicks_ { 12 }

  static bar_(match, step, unit, color) {
    var at = Math.clamp(unit, 0, 1)
    var rolling = match.state == Turn.rolling
    rect_(0.25, 0.852, 0.5, 0.098, panel)
    center_(labels_[step], 0.5, 0.851, 0.045, white)
    for (i in 0...4) {
      var x = 0.268 + i * 0.022
      rect_(x, 0.871, 0.012, 0.021, i <= step ? (i < step || rolling ? color : white) : line)
    }
    if (!rolling && Score.currentFrame(match.rolls(match.player)) == 0) {
      right_("A trava  ·  B volta", 0.736, 0.863, 0.037, hint)
    }
    var spin = step == 3
    var left = spin ? 0.35 : 0.27
    var span = spin ? 0.3 : 0.46
    rect_(left, 0.919, span, 0.014, line)
    if (step == 2) {
      rect_(left, 0.919, span * at, 0.014, color)
    } else if (spin) {
      var dead = span * Tuning.spinDeadZone
      rect_(0.5 - dead / 2, 0.91, dead, 0.032, zone)
      right_("curva", left - 0.014, 0.9, 0.037, hint)
      text_("curva", left + span + 0.014, 0.9, 0.037, hint)
    } else {
      rect_(0.499, 0.913, 0.002, 0.026, line)
    }
    if (!rolling && step > 0 && match.since < litTicks_) {
      var last = Math.clamp(Bars.unit(step - 1, match.locked(step - 1)), 0, 1)
      var from = step == 3 ? 0.35 : 0.27
      var width = step == 3 ? 0.3 : 0.46
      rect_(from + width * last - 0.008, 0.904, 0.016, 0.044, white)
    }
    var x = left + span * at
    rect_(x - 0.006, 0.904, 0.012, 0.044, white)
    rect_(x - 0.004, 0.907, 0.008, 0.038, color)
    if (spin) center_("reto", 0.5, 0.9, 0.037, white)
  }

  static pause(focus) {
    rect_(0.31, 0.27, 0.38, 0.46, Ui.panel)
    center_("PAUSA", 0.5, 0.29, 0.08, white)
    Ui.button("CONTINUAR", 0.5, 0.43, 0.28, 0.095, focus == 0)
    Ui.button("SAIR", 0.5, 0.55, 0.28, 0.095, focus == 1)
    Ui.center("A confirma     B volta", 0.5, 0.657, 0.037, Ui.light)
  }
}
