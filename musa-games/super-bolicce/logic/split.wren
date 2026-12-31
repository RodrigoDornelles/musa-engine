class Split {
  static columns {
    if (__columns == null) __columns = [3, 2, 4, 1, 3, 5, 0, 2, 4, 6]
    return __columns
  }

  static rows {
    if (__rows == null) __rows = [0, 1, 1, 2, 2, 2, 3, 3, 3, 3]
    return __rows
  }

  static mask(name) {
    var out = 0
    for (pin in name.split("-")) out = out | (1 << (Num.fromString(pin) - 1))
    return out
  }

  static count(mask) {
    var total = 0
    for (i in 0...10) {
      if (mask & (1 << i) != 0) total = total + 1
    }
    return total
  }

  static name(standing) {
    if (standing[0]) return null
    var used = List.filled(7, false)
    var pins = []
    for (i in 1...10) {
      if (!standing[i]) continue
      used[columns[i]] = true
      pins.add("%(i + 1)")
    }
    if (pins.count < 2) return null
    var first = used.indexOf(true)
    var last = 6
    while (!used[last]) last = last - 1
    for (column in first..last) {
      if (!used[column]) return pins.join("-")
    }
    return null
  }
}
