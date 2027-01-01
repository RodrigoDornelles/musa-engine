class Dimensions {
  static laneHalf { 0.527 }
  static laneEnd { 19.156 }
  static gutterWidth { 0.235 }
  static gutterCenter { 0.645 }
  static gutterBodyCenter { 0.6445 }
  static outerX { 0.762 }
  static kickbackX { 0.787 }
  static pitWidth { 1.63 }
  static pitDepth { 0.75 }
  static pitEnd { 19.85 }
  static floorLength { 19.456 }
  static floorCenter { 9.428 }
  static deckStart { 17.6 }

  static ballRadius { 0.109 }

  static pinRadius { 0.0605 }
  static pinHeight { 0.381 }
  static pinSpacing { 0.3048 }
  static pinRowDepth { 0.264 }
  static headPin { 18.288 }

  static pinSpots {
    var list = []
    for (row in 0...4) {
      for (i in 0..row) list.add(Vec3.new((row / 2 - i) * pinSpacing, pinHeight / 2, headPin + row * pinRowDepth))
    }
    return list
  }
}
