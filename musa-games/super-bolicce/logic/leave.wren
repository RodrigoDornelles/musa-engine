import "logic/split" for Split

class Leave {
  static names {
    if (__names == null) {
      __names = {}
      for (entry in [["BEDPOSTS", "7-10"], ["BIG FOUR", "4-6-7-10"], ["GREEK CHURCH", "4-6-7-8-10"], ["GREEK CHURCH", "4-6-7-9-10"],
          ["BABY SPLIT", "2-7"], ["BABY SPLIT", "3-10"], ["WOOLWORTH", "5-7"], ["WOOLWORTH", "5-10"], ["SOUR APPLE", "5-7-10"],
          ["CHRISTMAS TREE", "2-7-10"], ["CHRISTMAS TREE", "3-7-10"], ["SLEEPER", "2-8"], ["SLEEPER", "3-9"], ["SLEEPER", "1-5"]]) {
        __names[Split.mask(entry[1])] = entry[0]
      }
    }
    return __names
  }

  static name(standing) {
    var mask = 0
    for (i in 0...10) {
      if (standing[i]) mask = mask | (1 << i)
    }
    return names.containsKey(mask) ? names[mask] : null
  }
}
