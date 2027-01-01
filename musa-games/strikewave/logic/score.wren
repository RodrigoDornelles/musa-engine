class Score {
  static signature(all) {
    var hash = 1
    for (rolls in all) {
      hash = (hash * 13 + 12) % 65521
      for (pins in rolls) hash = (hash * 13 + pins + 1) % 65521
    }
    return hash
  }

  static frames(rolls) {
    var out = []
    var i = 0
    while (i < rolls.count && out.count < 9) {
      var frame = [rolls[i]]
      if (rolls[i] != 10) {
        if (i + 1 < rolls.count) frame.add(rolls[i + 1])
        i = i + 1
      }
      i = i + 1
      out.add(frame)
    }
    if (out.count == 9 && i < rolls.count) {
      var last = []
      for (k in i...rolls.count) last.add(rolls[k])
      out.add(last)
    }
    return out
  }

  static closed(frame, index) {
    if (index < 9) return frame[0] == 10 || frame.count == 2
    return frame.count == 3 || (frame.count == 2 && frame[0] + frame[1] < 10)
  }

  static done(rolls) {
    var list = frames(rolls)
    return list.count == 10 && closed(list[9], 9)
  }

  static currentFrame(rolls) {
    var list = frames(rolls)
    if (list.count == 0) return 0
    var last = list.count - 1
    return closed(list[last], last) && list.count < 10 ? list.count : last
  }

  static shownFrame(rolls, played) { played ? frames(rolls).count : currentFrame(rolls) + 1 }

  static currentBall(rolls) {
    var list = frames(rolls)
    var index = currentFrame(rolls)
    return index < list.count ? list[index].count + 1 : 1
  }

  static again(rolls) {
    var list = frames(rolls)
    return list.count > 0 && list.count < 10 && list[-1].count == 1 && list[-1][0] == 10
  }

  static next(all, player) {
    var list = frames(all[player])
    var last = list.count - 1
    if (!closed(list[last], last) || again(all[player])) return player
    if (all.all {|rolls| done(rolls) }) return null
    var at = (player + 1) % all.count
    while (done(all[at])) at = (at + 1) % all.count
    return at
  }

  static streak(rolls) {
    var count = 0
    for (frame in marks(rolls)) {
      for (mark in frame) count = mark == "X" ? count + 1 : 0
    }
    return count
  }

  static cumulative(rolls) {
    var out = List.filled(10, null)
    var list = frames(rolls)
    var start = 0
    var total = 0
    for (i in 0...list.count) {
      var frame = list[i]
      var value = null
      if (i == 9) {
        if (closed(frame, 9)) value = frame.reduce(0) {|sum, pins| sum + pins }
      } else if (frame[0] == 10) {
        if (start + 2 < rolls.count) value = 10 + rolls[start + 1] + rolls[start + 2]
      } else if (frame.count == 2) {
        if (frame[0] + frame[1] < 10) {
          value = frame[0] + frame[1]
        } else if (start + 2 < rolls.count) {
          value = 10 + rolls[start + 2]
        }
      }
      if (value == null) break
      total = total + value
      out[i] = total
      start = start + frame.count
    }
    return out
  }

  static total(rolls) {
    var total = 0
    for (value in cumulative(rolls)) {
      if (value != null) total = value
    }
    return total
  }

  static pending(rolls) { rolls.count > 0 && cumulative(rolls)[0] == null }

  static marks(rolls) {
    var out = []
    var list = frames(rolls)
    for (frame in list) {
      var marks = []
      var left = 10
      var fresh = true
      for (pins in frame) {
        if (fresh && pins == 10) {
          marks.add("X")
        } else if (!fresh && pins == left) {
          marks.add("/")
          fresh = true
          left = 10
        } else {
          marks.add(pins == 0 ? "-" : "%(pins)")
          left = left - pins
          fresh = false
        }
      }
      out.add(marks)
    }
    return out
  }
}
