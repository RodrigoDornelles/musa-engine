import "audio/bank" for Bank
import "scene/pointer" for Pointer

class Menu {
  static stack(items, width) {
    var count = items.count
    var top = 251 - count * 36 + 6
    for (i in 0...count) items[i][4] = [256 - width / 2, top + i * 36, width, 30]
    return items
  }

  static pair(yes, no, y) {
    yes[4] = [66, y, 180, 32]
    no[4] = [266, y, 180, 32]
    return [yes, no]
  }

  static row(items, y, h) {
    var width = ((500 - (items.count - 1) * 6) / items.count).floor.min(180)
    var left = 256 - ((items.count * (width + 6) - 6) / 2).floor
    for (i in 0...items.count) items[i][4] = [left + i * (width + 6), y, width, h]
    return items
  }

  static item(id, label) { [id, label, false, false, null] }
  static stepper(id, label) { [id, label, true, false, null] }

  static enabled_(items, from, step) {
    var count = items.count
    for (i in 0...count) {
      var at = (from + i * step + count * count) % count
      if (!items[at][3]) return at
    }
    return from
  }

  static input(items, focus, any) {
    var count = items.count
    focus = enabled_(items, focus.min(count - 1), 1)
    var step = (any.call(Button.down) ? 1 : 0) - (any.call(Button.up) ? 1 : 0)
    var side = (any.call(Button.right) ? 1 : 0) - (any.call(Button.left) ? 1 : 0)
    if (!items[focus][2]) step = step + side
    var next = step == 0 ? focus : enabled_(items, (focus + step + count) % count, step.sign)
    var over = Pointer.over(items.map {|item| item[4] }.toList)
    if (over != null && !items[over][3] && (Pointer.moved || Pointer.click)) next = over
    if (next != focus) Bank.tick.play(100, 0, 1)
    focus = next
    var item = items[focus]
    var turn = item[2] ? side - Pointer.wheel : 0
    var action = null
    var move = 1
    if (any.call(Button.b) || Pointer.back) {
      action = "back"
    } else if (turn != 0) {
      action = item[0]
      move = turn.sign
    } else if (any.call(Button.a)) {
      action = item[0]
    } else if (Pointer.click && over != null && !items[over][3]) {
      action = item[0]
      var canvas = Pointer.canvas()
      if (item[2] && canvas[0] < item[4][0] + item[4][2] * 0.3) move = -1
    }
    return [focus, action, move]
  }

  static view(items, focus, extra) {
    var list = []
    for (i in 0...items.count) {
      var item = items[i]
      var r = item[4]
      list.add([item[1], r[0], r[1], r[2], r[3], i == focus, item[3], item[2]])
    }
    extra["items"] = list
    extra["key"] = "%(list) %(extra["title"]) %(extra["status"]) %(extra["notes"]) %(extra["table"]) %(I18n.language)"
    return extra
  }
}
