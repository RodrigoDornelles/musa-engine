import "logic/split" for Split

class Leave {
  static names {
    if (__names == null) {
      __names = {}
      for (entry in [["7-10", ["BEDPOSTS", "GOAL POSTS", "SNAKE EYES", "1001"]], ["4-6-7-10", ["BIG FOUR", "GOLDEN GATE", "BIG EARS", "GRANDMA'S TEETH", "2002"]],
          ["4-6-7-8-10", ["GREEK CHURCH"]], ["4-6-7-9-10", ["GREEK CHURCH"]], ["2-7", ["BABY SPLIT"]], ["3-10", ["BABY SPLIT"]],
          ["5-7", ["WOOLWORTH", "KRESGE", "DIME STORE"]], ["5-10", ["WOOLWORTH", "KRESGE", "DIME STORE"]], ["5-7-10", ["SOUR APPLE", "LILLY", "THREE WISE MEN"]],
          ["2-7-10", ["CHRISTMAS TREE", "COCKED HAT"]], ["3-7-10", ["CHRISTMAS TREE", "COCKED HAT"]],
          ["2-8", ["SLEEPER", "JOÃO E MARIA"]], ["3-9", ["SLEEPER", "JOÃO E MARIA"]], ["1-5", ["SLEEPER", "JOÃO E MARIA"]]]) {
        __names[Split.mask(entry[0])] = entry[1]
      }
    }
    return __names
  }

  static name(standing) { name(standing, 0) }

  static name(standing, turn) {
    var mask = 0
    for (i in 0...10) {
      if (standing[i]) mask = mask | (1 << i)
    }
    if (Split.count(mask) == 1) return "TAP"
    return names.containsKey(mask) ? names[mask][turn % names[mask].count] : null
  }
}
