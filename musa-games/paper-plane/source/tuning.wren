class Tuning {
  static cruiseSpeed { 10 }
  static minSpeed { 6 }
  static maxBank { 0.75 }
  static bankRate { 5 }
  static bankDrift { 0.9 }
  static bankReturn { 1.6 }
  static driftInertia { 1.8 }
  static yawFollow { 0.55 }
  static maxPitch { 0.5 }
  static pitchRate { 1.1 }
  static levelRate { 1.5 }
  static boost { 6 }
  static floor { 2.2 }
  static ceiling { 16 }
  static startHeight { 7 }
  static bodyRadius { 0.3 }
  static stunTime { 0.6 }
  static crashSlowdown { 0.55 }

  static windSpeed { 2 }
  static windGust { 4 }
  static vortexStrength { 12 }
  static windCarry { 0.5 }
  static windRoll { 0.35 }
  static windLift { 0.25 }

  static treeCell { 12 }
  static treeSpacing { 1.2 }
  static treeBands { 12 }
  static treeTightness { 0.85 }
  static treeDensity { 0.62 }
  static sunDirection { Vec3.new(-0.4, -1, -0.5) }
  static sunColor { Vec3.new(0.85, 0.85, 0.8) }
  static skyLight { Vec3.new(0.35, 0.38, 0.45) }

  static hillHeight { 7 }
  static hillLength { 140 }
  static groundSize { 640 }
  static groundCells { 40 }
  static rockRange { 110 }

  static treeHeight { 22 }
  static treeNear { 110 }
  static corridor { 26 }
  static flatBand { 30 }
  static flatAngle { 52 }
  static trunkColor { Vec4.new(0.34, 0.2, 0.1, 1) }
  static driftBack { 5 }
  static coreWidth { 14 }
  static coreKeep { 0.45 }
  static vignette { 0.85 }
  static trunkHeight { 0.5 }
  static treeSizeMin { 0.55 }
  static treeSizeMax { 1.9 }
  static planeScale { 0.42 }
  static rockNear { 40 }
  static grassLodNear { 18 }
  static grassLodFar { 36 }
  static treeRange { 200 }
  static treeClearance { 24 }
  static grassCell { 16 }
  static grassClumps { 90 }
  static grassRange { 55 }
  static cloudCell { 90 }
  static cloudRange { 320 }
  static fogStart { 50 }
  static fogEnd { 205 }
}
