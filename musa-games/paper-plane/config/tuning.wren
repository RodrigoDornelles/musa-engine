class Tuning {
  static gravity { -9.8 }
  static treePack { "assets/low_poly_tree_pack/scene.gltf" }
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
  static sunAzimuth { 60 }
  static sunElevation { 46 }
  static dayLength { 240 }
  static timeSpeed { 1 }
  static dayStart { 10 }
  static fixedHour { -1 }
  static overcast { 0 }
  static sunMaxElevation { 62 }
  static moonMaxElevation { 48 }
  static moonStrength { 0.55 }
  static sunDirection(time) { Sun.direction(sunAzimuth, sunElevation) }
  static sunColor { Vec3.new(0.98, 0.9, 0.74) }
  static skyLight { Vec3.new(0.4, 0.47, 0.62) }
  static bounceLight { Vec3.new(0.3, 0.34, 0.2) }
  static leafColors { [Vec4.new(0.3, 0.58, 0.22, 1), Vec4.new(0.24, 0.52, 0.25, 1), Vec4.new(0.36, 0.62, 0.2, 1), Vec4.new(0.2, 0.46, 0.28, 1), Vec4.new(0.42, 0.62, 0.22, 1), Vec4.new(0.28, 0.55, 0.3, 1)] }
  static treeShade { 0.62 }
  static treeShadow { 0.5 }
  static treeShadowRange { 95 }
  static rockShadowRange { 60 }
  static cloudShadow { 0.25 }
  static cloudShadowRange { 220 }
  static planeShadow { 0.9 }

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
