class Tuning {
  static players { 6 }
  static ports { 4 }
  static fov { 45 }
  static aimFov { 23 }

  static haze { 0 }
  static hazeRanges { [null, [8, 70], [4, 36], [3, 28]] }
  static hazePins { 0.15 }
  static hazeLane { 0.4 }

  static gravity { [0, -9.81, 0] }
  static fixedStep { 1 / 120 }
  static iterations { 10 }

  static laneFriction { 0.2 }
  static laneRestitution { 0.1 }
  static ballMass { 6.35 }
  static ballFriction { 0.2 }
  static ballRestitution { 0.2 }
  static ballLinearDamping { 0.005 }
  static ballAngularDamping { 0.01 }
  static pinMass { 1.53 }
  static pinFriction { 0.35 }
  static pinRestitution { 0.6 }
  static pinLinearDamping { 0.02 }
  static pinAngularDamping { 0.8 }

  static pitHidden { -0.45 }
  static pitSpeed { 1.2 }

  static latRange { 0.42 }
  static angleRange { 1.8 }
  static forceMin { 4.5 }
  static forceMax { 9.0 }
  static spinDeadZone { 0.15 }
  static spinPush { 1.2 }
  static spinStart { 12 }

  static prepareTicks { 30 }
  static turnTicks { 70 }
  static okTicks { 45 }
  static plainParty { 150 }
  static strikeParty { 210 }
  static doubleParty { 225 }
  static turkeyParty { 240 }
  static strikeLock { 150 }
  static spareParty { 180 }
  static spareLock { 120 }
  static overTicks { 120 }
  static skipTicks { 30 }
  static ceremonyTicks { 180 }
  static throwTicks { 600 }
  static slowTicks { 30 }
  static slowSpeed { 0.15 }
  static quietTicks { 30 }
  static settleTicks { 240 }
  static signFollowsPlayer { true }
  static screenTicks { 4 }
  static blinkTicks { 8 }
  static partyDelay { 0 }
}
