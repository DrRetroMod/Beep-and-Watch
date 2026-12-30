// The parts of the unit pictures that make the device controller (face.cpp). Areas are fractions of the unit picture (the one
// kHotspots names) and may be generous: what does not belong to them is left out, as long as it touches the edge of the area.
// The first entry of a part that names the game counts, with all others that have the same list; "" is every other game of the shell.
enum class Part : uint8_t { Left, Right, Small, Tiny, Logo, Art, Art2, Base, Second };
// Tiny: ACL and Alarm. Base: where to look for a clean piece of the surface. Second: the same for the other surface of the unit.
enum : uint16_t {
    fSecond = 1,  // lies on the other surface
    fHard = 2,    // a plate of its own on the unit, with clean edges
    fBand = 4,    // the lines behind it run on across the display
    fEach = 8,    // Second: a plate around each thumb's part, with a line along it
    fUnder = 16,  // Second: one field behind both thumbs' parts
    fTop = 32,    // Second: along the top, further down in the middle
    fBottom = 64, // Second: the lower part of the display
    fFlat = 128,  // one colour behind it, whatever is at its edges
    fKeep = 256,  // reaches the edges and is wanted all the same
    fRow = 512,   // Second: a plate behind the small ones
    fOnly = 1024, // just what the button is on, not what is printed around it
};
// size: how large the button itself is there (its longer side, as a fraction of the width of the picture), mm: how large it should be.
// down, right: moved by this much; zoom: drawn larger or smaller than the rest of its part.
struct FaceSpot { float shape; const char* games; Part part; float x0, y0, x1, y1; float size = 0, mm = 0; uint16_t flags = 0; float down = 0, right = 0, zoom = 1; };
constexpr float kRound = 13, kCross = 26, kPill = 9;
using P = Part;
static const FaceSpot kFace[] = {
    // Wide Screen and New Wide Screen
    {kWide, "fireatk", P::Left, .019f, .583f, .158f, .925f, .055f, kRound, fBand}, {kWide, "fireatk", P::Right, .842f, .583f, .981f, .925f, .055f, kRound, fBand},
    {kWide, "tbridge", P::Left, .019f, .605f, .180f, .885f, .069f, kRound, fBand}, {kWide, "tbridge", P::Right, .825f, .605f, .974f, .885f, .069f, kRound, fBand},
    {kWide, "manhole egg mmouse", P::Left, .019f, .574f, .190f, .940f, .055f, kRound}, {kWide, "manhole egg mmouse", P::Right, .810f, .574f, .981f, .940f, .055f, kRound},
    {kWide, "dkjr", P::Left, .024f, .580f, .198f, .8685f, .047f, kRound}, {kWide, "dkjr", P::Left, .072f, .8740f, .198f, .9180f, .047f, kRound, 0, -.010f},
    {kWide, "bfightn climbern smbn", P::Left, .024f, .580f, .198f, .925f, .047f, kRound},
    {kWide, "mariocm", P::Left, .024f, .610f, .199f, .885f, .061f, kRound},
    {kWide, "stennis", P::Right, .814f, .4950f, .974f, .5475f, .056f, kRound, 0, .010f}, {kWide, "stennis", P::Right, .814f, .5475f, .974f, .7075f, .056f, kRound, fOnly}, {kWide, "stennis", P::Right, .814f, .7085f, .974f, .8610f, .056f, kRound, fOnly, -.026f}, {kWide, "stennis", P::Right, .814f, .8562f, .974f, .925f, .056f, kRound, 0, -.026f},
    {kWide, "tfish mariotj", P::Left, .022f, .607f, .192f, .893f, .069f, kRound}, {kWide, "tfish mariotj", P::Right, .808f, .624f, .980f, .893f, .069f, kRound},
    {kWide, "", P::Left, .026f, .605f, .186f, .885f, .069f, kRound}, {kWide, "", P::Right, .814f, .605f, .974f, .885f, .069f, kRound},
    {kWide, "tbridge", P::Small, .826f, .080f, .9140f, .450f, .047f, kPill}, {kWide, "", P::Small, .826f, .080f, .9095f, .450f, .047f, kPill}, {kWide, "tbridge", P::Tiny, .9140f, .105f, .973f, .395f}, {kWide, "", P::Tiny, .9095f, .105f, .973f, .395f},
    {kWide, "bfightn dkjr climbern smbn mariocm manhole mariotj", P::Logo, .030f, .095f, .186f, .315f}, {kWide, "tfish", P::Logo, .030f, .095f, .186f, .3190f}, {kWide, "", P::Logo, .030f, .110f, .180f, .385f},
    {kWide, "bfightn climbern smbn", P::Art, .022f, .335f, .199f, .585f}, {kWide, "dkjr mariocm", P::Art, .025f, .325f, .192f, .592f}, {kWide, "manhole", P::Art, .022f, .345f, .192f, .545f},
    {kWide, "mmouse", P::Art, .028f, .365f, .178f, .570f}, {kWide, "popeye stennis", P::Art, .028f, .383f, .178f, .597f}, {kWide, "tfish", P::Art, .024f, .3190f, .1955f, .6035f}, {kWide, "mariotj", P::Art, .022f, .325f, .192f, .595f},
    {kWide, "mariotj", P::Art2, .815f, .4250f, .965f, .6320f},
    {kWide, "", P::Base, .026f, .062f, .186f, .935f},
    // Silver and Gold: the names are above a ridge, the buttons below it
    // Judge: the characters would cost the buttons a quarter of their size
    {kGold, "judge", P::Left, .1030f, .5500f, .1600f, .5850f, .064f, kRound, 0, .010f}, {kGold, "judge", P::Left, .0835f, .5930f, .1800f, .7395f, .064f, kRound, fOnly}, {kGold, "judge", P::Left, .1000f, .7385f, .1600f, .7665f, .064f, kRound}, {kGold, "judge", P::Left, .0835f, .7665f, .1800f, .9150f, .064f, kRound, fOnly},
    {kGold, "judge", P::Right, .8480f, .5500f, .9000f, .5850f, .064f, kRound, 0, .010f}, {kGold, "judge", P::Right, .8210f, .5930f, .9175f, .7395f, .064f, kRound, fOnly}, {kGold, "judge", P::Right, .8480f, .7385f, .9010f, .7665f, .064f, kRound}, {kGold, "judge", P::Right, .8210f, .7665f, .9175f, .9150f, .064f, kRound, fOnly},
    {kGold, "flagman lion manholeg", P::Left, .038f, .560f, .200f, .9395f, .064f, kRound}, {kGold, "flagman lion manholeg", P::Right, .795f, .560f, .961f, .9395f, .064f, kRound},
    {kGold, "", P::Left, .040f, .545f, .200f, .830f, .075f, kRound}, {kGold, "", P::Right, .795f, .545f, .960f, .830f, .075f, kRound},
    {kGold, "", P::Small, .4550f, .7120f, .5690f, .7680f, .052f, kPill, 0, .060f, .010f}, {kGold, "", P::Small, .4550f, .8090f, .5690f, .9290f, .052f, kPill, fFlat | fOnly, 0, .010f},
    {kGold, "", P::Small, .5690f, .7120f, .6760f, .7680f, .052f, kPill, 0, .060f}, {kGold, "", P::Small, .5690f, .8090f, .6760f, .9290f, .052f, kPill, fFlat | fOnly},
    {kGold, "", P::Small, .6760f, .7120f, .7720f, .7680f, .052f, kPill, 0, .060f, -.010f}, {kGold, "", P::Small, .6760f, .8090f, .7830f, .9290f, .052f, kPill, fFlat | fOnly, 0, -.010f},
    {kGold, "helmet lion manholeg", P::Tiny, .240f, .7040f, .440f, .7680f, 0, 0, fFlat, .048f}, {kGold, "helmet lion manholeg", P::Tiny, .240f, .8090f, .440f, .930f, 0, 0, fFlat},
    {kGold, "", P::Tiny, .285f, .7040f, .400f, .7680f, 0, 0, fFlat, .048f}, {kGold, "", P::Tiny, .285f, .8090f, .400f, .930f, 0, 0, fFlat},
    {kGold, "", P::Logo, .050f, .100f, .212f, .300f}, {kGold, "", P::Art, .785f, .100f, .960f, .230f}, {kGold, "", P::Base, .040f, .300f, .200f, .540f},
    // Multi Screen, one LCD above the other
    {kFold, "dkong", P::Left, .046f, .770f, .211f, .948f, .136f, kCross, fSecond}, {kFold, "dkong", P::Right, .785f, .765f, .952f, .948f, .069f, kRound, fSecond},
    {kFold, "dkong2 ghouse", P::Left, .049f, .783f, .211f, .948f, .136f, kCross, fSecond}, {kFold, "dkong2 ghouse", P::Right, .785f, .783f, .946f, .948f, .069f, kRound, fSecond},
    {kFold, "gcliff bsweep", P::Left, .040f, .768f, .222f, .950f, .136f, kCross}, {kFold, "gcliff", P::Right, .780f, .798f, .960f, .948f, .069f, kRound},
    {kFold, "zelda", P::Left, .034f, .760f, .226f, .955f, .136f, kCross}, {kFold, "zelda", P::Right, .775f, .803f, .963f, .930f, .069f, kRound},
    {kFold, "opanic", P::Left, .046f, .772f, .211f, .925f, .069f, kRound, fSecond}, {kFold, "opanic", P::Right, .785f, .772f, .952f, .925f, .069f, kRound, fSecond},
    {kFold, "sbuster", P::Left, .040f, .803f, .220f, .948f, .069f, kRound}, {kFold, "sbuster", P::Right, .778f, .803f, .960f, .948f, .069f, kRound},
    {kFold, "mickdon", P::Left, .035f, .772f, .222f, .955f, .138f, kCross}, {kFold, "mickdon", P::Right, .775f, .772f, .965f, .955f, .139f, kCross},
    {kFold, "squish", P::Left, .035f, .750f, .222f, .950f, .138f, kCross}, {kFold, "squish", P::Right, .775f, .775f, .966f, .920f, .139f, kCross},
    {kFold, "bjack", P::Left, .034f, .7480f, .227f, .7835f, .055f, kRound, 0, .008f, 0, .76f}, {kFold, "bjack", P::Left, .087f, .7840f, .185f, .8530f, .055f, kRound}, {kFold, "bjack", P::Left, .087f, .8570f, .185f, .9288f, .055f, kRound, 0, -.0135f}, {kFold, "bjack", P::Left, .034f, .9290f, .227f, .9597f, .055f, kRound, 0, -.0195f, 0, .76f},
    {kFold, "bjack", P::Right, .773f, .7480f, .966f, .7835f, .055f, kRound, 0, .008f, 0, .76f}, {kFold, "bjack", P::Right, .820f, .7840f, .918f, .8530f, .055f, kRound}, {kFold, "bjack", P::Right, .820f, .8570f, .918f, .9288f, .055f, kRound, 0, -.0135f}, {kFold, "bjack", P::Right, .773f, .9290f, .966f, .9597f, .055f, kRound, 0, -.0195f, 0, .76f},
    {kFold, "pinball", P::Left, .0600f, .790f, .1900f, .925f, .073f, kRound, fHard}, {kFold, "pinball", P::Right, .8030f, .790f, .9330f, .925f, .073f, kRound, fHard},
    {kFold, "pinball", P::Small, .7790f, .538f, .8955f, .735f, .047f, kPill, fHard}, {kFold, "pinball", P::Logo, .0295f, .535f, .2290f, .700f, 0, 0, fHard},
    {kFold, "bjack", P::Small, .800f, .545f, .8980f, .728f, .047f, kPill, fSecond}, {kFold, "bjack", P::Tiny, .8980f, .575f, .950f, .692f, 0, 0, fSecond}, {kFold, "bjack", P::Logo, .038f, .537f, .221f, .690f, 0, 0, fHard},
    {kFold, "gcliff squish zelda", P::Small, .815f, .540f, .8975f, .723f, .047f, kPill}, {kFold, "", P::Small, .815f, .540f, .8975f, .728f, .047f, kPill}, {kFold, "pinball", P::Tiny, .8965f, .588f, .9585f, .686f, 0, 0, fHard}, {kFold, "", P::Tiny, .8975f, .560f, .958f, .692f},
    {kFold, "", P::Logo, .050f, .558f, .205f, .668f},
    {kFold, "bsweep gcliff", P::Art, .040f, .662f, .224f, .779f}, {kFold, "mickdon", P::Art, .034f, .655f, .223f, .772f}, {kFold, "sbuster", P::Art, .080f, .725f, .180f, .803f}, {kFold, "zelda", P::Art, .034f, .655f, .226f, .758f},
    {kFold, "bsweep", P::Art2, .8165f, .787f, .9195f, .8945f}, {kFold, "gcliff", P::Art2, .790f, .7140f, .960f, .8040f}, {kFold, "sbuster", P::Art2, .820f, .728f, .930f, .803f}, {kFold, "zelda", P::Art2, .785f, .723f, .955f, .802f},
    {kFold, "dkong", P::Base, .046f, .655f, .220f, .738f}, {kFold, "dkong", P::Second, .048f, .755f, .210f, .945f, 0, 0, fEach},
    {kFold, "opanic", P::Base, .034f, .655f, .226f, .735f}, {kFold, "opanic", P::Second, .048f, .755f, .210f, .945f, 0, 0, fEach},
    {kFold, "dkong2 ghouse", P::Base, .046f, .655f, .200f, .745f}, {kFold, "dkong2 ghouse", P::Second, .785f, .783f, .946f, .955f, 0, 0, fBottom},
    {kFold, "bjack", P::Second, .800f, .708f, .955f, .733f, 0, 0, fRow},
    {kFold, "pinball bjack", P::Base, .240f, .880f, .355f, .970f},
    {kFold, "", P::Base, .034f, .540f, .226f, .955f},
    // Multi Screen, side by side
    {kPair, "mario", P::Left, .055f, .655f, .222f, .900f, .090f, kCross}, {kPair, "mario", P::Right, .790f, .655f, .8530f, .900f, .090f, kCross}, {kPair, "mario", P::Right, .8530f, .655f, .925f, .900f, .090f, kCross, 0, 0, -.1255f},
    {kPair, "lboat", P::Left, .095f, .690f, .240f, .870f, .047f, kRound}, {kPair, "lboat", P::Right, .776f, .690f, .8480f, .870f, .047f, kRound}, {kPair, "lboat", P::Right, .8480f, .730f, .925f, .830f, .047f, kRound, 0, 0, -.142f},
    {kPair, "rshower", P::Left, .050f, .660f, .222f, .935f, .092f, kCross}, {kPair, "rshower", P::Right, .772f, .690f, .8530f, .930f, .047f, kRound}, {kPair, "rshower", P::Right, .8530f, .720f, .925f, .840f, .047f, kRound, 0, 0, -.139f},
    // those with two controllers on leads: only their colour, behind plain buttons
    {kPair, "boxing dkong3 dkhockey", P::Base, .035f, .240f, .140f, .690f}, {kPair, "boxing dkong3 dkhockey", P::Small, 0, 0, 0, 0}, {kPair, "boxing dkong3 dkhockey", P::Tiny, 0, 0, 0, 0},
    {kPair, "boxing dkong3 dkhockey", P::Logo, 0, 0, 0, 0}, {kPair, "boxing dkong3 dkhockey", P::Art, 0, 0, 0, 0}, {kPair, "boxing dkong3 dkhockey", P::Second, 0, 0, 0, 0},
    {kPair, "", P::Small, .575f, .648f, .732f, .792f, .036f, kPill, fSecond}, {kPair, "", P::Tiny, .305f, .660f, .418f, .792f, 0, 0, fSecond},
    {kPair, "", P::Logo, .543f, .822f, .738f, .934f}, {kPair, "", P::Art, .266f, .818f, .4635f, .930f},
    {kPair, "", P::Base, .225f, .825f, .263f, .930f}, {kPair, "", P::Second, .285f, .652f, .462f, .790f, 0, 0, fTop},
    // Crystal Screen: the metal around the caps counts, they are too small themselves
    {kCrystal, "bfight", P::Left, .028f, .420f, .248f, .890f, .053f, kRound},
    {kCrystal, "", P::Left, .028f, .465f, .248f, .890f, .053f, kRound}, {kCrystal, "", P::Right, .775f, .600f, .955f, .870f, .064f, kRound}, {kCrystal, "", P::Small, .026f, .2850f, .2525f, .412f, .040f, 7.7f}, {kCrystal, "", P::Tiny, .026f, .140f, .2525f, .2850f},
    {kCrystal, "", P::Logo, .800f, .075f, .930f, .225f}, {kCrystal, "", P::Art, .7485f, .225f, .974f, .588f}, {kCrystal, "", P::Base, .028f, .420f, .248f, .930f},
    // Panorama Screen
    {kPanorama, "dkcirc mmousep", P::Left, .145f, .632f, .345f, .768f, .105f, kRound, fSecond},
    {kPanorama, "dkjrp", P::Left, .145f, .6340f, .3660f, .786f, .170f, kCross, fSecond | fFlat},
    {kPanorama, "", P::Left, .145f, .6400f, .3580f, .756f, .169f, kCross, fSecond | fFlat}, {kPanorama, "", P::Right, .652f, .632f, .855f, .768f, .105f, kRound, fSecond},
    {kPanorama, "", P::Small, .4640f, .7938f, .8640f, .9210f, .051f, kPill},
    {kPanorama, "", P::Tiny, .5850f, .9225f, .6500f, .972f, 0, 0, 0, 0, .097f}, {kPanorama, "", P::Tiny, .6650f, .9225f, .7620f, .972f, 0, 0, 0, .042f},
    {kPanorama, "", P::Logo, .130f, .864f, .476f, .947f}, {kPanorama, "", P::Art, .350f, .6440f, .665f, .7885f, 0, 0, fSecond | fFlat},
    {kPanorama, "", P::Base, .140f, .812f, .460f, .864f}, {kPanorama, "", P::Second, .350f, .760f, .390f, .786f, 0, 0, fUnder},
    // Super Color
    {kSuper, "ssparky", P::Right, .640f, .742f, .930f, .892f, .145f, kRound, fFlat},
    {kSuper, "", P::Left, .055f, .7400f, .430f, .892f, .225f, kCross, fFlat}, {kSuper, "", P::Right, .545f, .7305f, .930f, .892f, .233f, kCross, fFlat}, {kSuper, "", P::Small, .280f, .908f, .930f, .974f, .068f, kPill},
    {kSuper, "", P::Base, .440f, .740f, .540f, .890f},
    // Table Top
    {kTable, "", P::Left, .2185f, .7155f, .2825f, .7865f, .118f, kRound, fKeep}, {kTable, "", P::Left, .1850f, .7865f, .3250f, .8380f, .118f, kRound, fKeep},
    {kTable, "", P::Left, .1040f, .7920f, .1810f, .8240f, .118f, kRound}, {kTable, "", P::Left, .3320f, .7920f, .4090f, .8240f, .118f, kRound}, {kTable, "", P::Right, .669f, .7735f, .812f, .8465f, .118f, kRound, fKeep},
    {kTable, "", P::Small, .495f, .710f, .790f, .7655f, .060f, kPill}, {kTable, "", P::Tiny, .440f, .775f, .570f, .848f},
    {kTable, "", P::Base, .585f, .775f, .635f, .835f},
};
