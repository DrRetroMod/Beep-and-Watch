// Pieces of the unit pictures that hold the buttons, for "Touch buttons look" on artwork: kept clear of the outer edges,
// the LCD frame and anything printed that would be cut in half. Left, top, right, bottom as fractions of the unit picture
// (the one kHotspots names). Left and Right: what each thumb had. Small: Game A and so on, one or two pieces.
// PanelL and PanelR: everything beside the LCD; units with their controls under the LCD have one PanelL or two halves.
// The first entry of a kind that names the game counts; "" is every other game of the same shell. `shape`: width / height of the picture.
struct CutSpot { float shape; const char* games; Cut kind; float x0, y0, x1, y1; };
constexpr float kWide = 2611.f / 1579, kGold = 2227.f / 1500, kFold = 1767.f / 2199, kPair = 2068.f / 1146, kCrystal = 3273.f / 1398, kPanorama = 2548.f / 3625, kSuper = 997.f / 2094, kTable = 634.f / 1011;
static const CutSpot kCuts[] = {
    // Wide Screen and New Wide Screen
    {kWide, "fireatk manhole egg mmouse", Cut::Left, .019f, .574f, .190f, .940f}, {kWide, "fireatk manhole egg mmouse", Cut::Right, .810f, .574f, .981f, .940f},
    {kWide, "bfightn dkjr climbern smbn", Cut::Left, .026f, .580f, .198f, .925f},
    {kWide, "mariocm", Cut::Left, .026f, .610f, .199f, .885f},
    {kWide, "stennis", Cut::Right, .814f, .495f, .974f, .925f},
    {kWide, "tfish", Cut::Left, .022f, .605f, .192f, .893f}, {kWide, "tfish", Cut::Right, .808f, .605f, .980f, .893f},
    {kWide, "mariotj", Cut::Left, .026f, .628f, .186f, .885f}, {kWide, "mariotj", Cut::Right, .814f, .628f, .974f, .885f},
    {kWide, "", Cut::Left, .026f, .605f, .186f, .885f}, {kWide, "", Cut::Right, .814f, .605f, .974f, .885f}, {kWide, "mariotj", Cut::Small, .822f, .082f, .974f, .443f}, {kWide, "", Cut::Small, .822f, .080f, .974f, .453f},
    {kWide, "tfish mariotj", Cut::PanelL, .022f, .062f, .192f, .935f}, {kWide, "tfish mariotj", Cut::PanelR, .808f, .062f, .978f, .935f},
    {kWide, "bfightn dkjr climbern smbn mariocm", Cut::PanelL, .021f, .062f, .199f, .935f},
    {kWide, "fireatk manhole egg mmouse", Cut::PanelL, .019f, .062f, .190f, .940f}, {kWide, "fireatk manhole egg mmouse", Cut::PanelR, .810f, .062f, .981f, .940f},
    {kWide, "", Cut::PanelL, .026f, .062f, .186f, .935f}, {kWide, "", Cut::PanelR, .814f, .062f, .974f, .935f},
    // Silver and Gold
    {kGold, "judge", Cut::Left, .040f, .480f, .200f, .935f}, {kGold, "judge", Cut::Right, .795f, .480f, .963f, .935f}, {kGold, "judge", Cut::Small, .285f, .704f, .785f, .945f},
    {kGold, "flagman lion manholeg", Cut::Left, .040f, .570f, .200f, .935f}, {kGold, "flagman lion manholeg", Cut::Right, .795f, .570f, .960f, .935f},
    {kGold, "helmet lion manholeg", Cut::Small, .245f, .704f, .785f, .930f},
    {kGold, "", Cut::Left, .040f, .545f, .200f, .830f}, {kGold, "", Cut::Right, .795f, .545f, .960f, .830f}, {kGold, "", Cut::Small, .285f, .704f, .785f, .930f},
    {kGold, "", Cut::PanelL, .038f, .065f, .205f, .940f}, {kGold, "", Cut::PanelR, .790f, .065f, .963f, .940f},
    // Multi Screen, one LCD above the other
    {kFold, "mickdon", Cut::Left, .035f, .775f, .222f, .955f}, {kFold, "mickdon", Cut::Right, .775f, .775f, .965f, .955f},
    {kFold, "bjack", Cut::Left, .026f, .742f, .230f, .963f}, {kFold, "bjack", Cut::Right, .768f, .742f, .970f, .963f},
    {kFold, "zelda", Cut::Left, .029f, .758f, .229f, .955f}, {kFold, "zelda", Cut::Right, .775f, .803f, .965f, .930f},
    {kFold, "squish", Cut::Left, .035f, .748f, .222f, .945f}, {kFold, "squish", Cut::Right, .778f, .775f, .969f, .915f},
    {kFold, "pinball", Cut::Left, .030f, .760f, .225f, .925f}, {kFold, "pinball", Cut::Right, .772f, .760f, .967f, .925f}, {kFold, "pinball", Cut::Small, .775f, .545f, .965f, .735f},
    {kFold, "dkong2 ghouse", Cut::Left, .049f, .781f, .211f, .948f}, {kFold, "dkong2 ghouse", Cut::Right, .785f, .778f, .946f, .948f},
    {kFold, "gcliff bsweep", Cut::Left, .046f, .768f, .217f, .948f}, {kFold, "gcliff", Cut::Right, .785f, .800f, .953f, .948f},
    {kFold, "sbuster", Cut::Left, .046f, .803f, .217f, .948f}, {kFold, "sbuster", Cut::Right, .785f, .803f, .953f, .948f},
    {kFold, "gcliff squish", Cut::Small, .815f, .540f, .960f, .723f},
    {kFold, "", Cut::Left, .046f, .755f, .217f, .948f}, {kFold, "", Cut::Right, .785f, .755f, .953f, .948f}, {kFold, "", Cut::Small, .815f, .540f, .960f, .730f},
    {kFold, "", Cut::PanelL, .029f, .530f, .229f, .960f}, {kFold, "", Cut::PanelR, .770f, .530f, .969f, .960f},
    // Multi Screen, side by side
    {kPair, "lboat", Cut::Left, .100f, .690f, .240f, .870f}, {kPair, "lboat", Cut::Right, .778f, .690f, .923f, .870f},
    {kPair, "", Cut::Left, .045f, .660f, .225f, .938f}, {kPair, "", Cut::Right, .768f, .670f, .948f, .938f},
    {kPair, "", Cut::Small, .300f, .665f, .410f, .790f}, {kPair, "", Cut::Small2, .572f, .655f, .730f, .785f},
    {kPair, "", Cut::PanelL, .042f, .622f, .468f, .942f}, {kPair, "", Cut::PanelR, .533f, .622f, .959f, .942f},
    // Crystal Screen
    {kCrystal, "bfight", Cut::Left, .030f, .420f, .245f, .885f},
    {kCrystal, "", Cut::Left, .030f, .475f, .245f, .885f}, {kCrystal, "", Cut::Right, .775f, .600f, .955f, .870f}, {kCrystal, "", Cut::Small, .028f, .140f, .252f, .415f},
    {kCrystal, "", Cut::PanelL, .028f, .070f, .252f, .930f}, {kCrystal, "", Cut::PanelR, .749f, .070f, .974f, .930f},
    // Panorama Screen
    {kPanorama, "dkcirc mmousep", Cut::Left, .150f, .635f, .335f, .782f}, {kPanorama, "dkjrp", Cut::Left, .146f, .645f, .352f, .820f},
    {kPanorama, "", Cut::Left, .146f, .645f, .352f, .782f}, {kPanorama, "", Cut::Right, .660f, .635f, .850f, .782f}, {kPanorama, "", Cut::Small, .472f, .794f, .855f, .970f},
    {kPanorama, "", Cut::PanelL, .127f, .600f, .871f, .976f},
    // Super Color
    {kSuper, "ssparky", Cut::Right, .660f, .745f, .920f, .900f},
    {kSuper, "", Cut::Left, .065f, .730f, .425f, .900f}, {kSuper, "", Cut::Right, .550f, .730f, .915f, .900f}, {kSuper, "", Cut::Small, .280f, .912f, .915f, .976f},
    {kSuper, "", Cut::PanelL, .060f, .730f, .940f, .976f},
    // Table Top
    {kTable, "", Cut::Left, .085f, .715f, .425f, .845f}, {kTable, "", Cut::Right, .640f, .774f, .830f, .847f}, {kTable, "", Cut::Small, .440f, .775f, .570f, .851f}, {kTable, "", Cut::Small2, .495f, .715f, .775f, .766f},
    {kTable, "", Cut::PanelL, .060f, .705f, .940f, .865f},
};
