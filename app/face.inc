// The parts of the unit pictures that make the device controller (face.cpp). Areas are fractions of the unit picture (the one
// kHotspots names) and may be generous: what does not belong to them is left out, as long as it touches the edge of the area.
// The first entry of a part that names the game counts, with all others that have the same list; "" is every other game of the shell.
// size: how large the button itself is there (its longer side, as a fraction of the width of the picture), mm: how large it should be.
// down, right: moved by this much; zoom: drawn larger or smaller than the rest of its part; turn: set straight, by this many degrees
// (the area is then the one around its middle that is cut out after turning).
struct FaceSpot { float shape; const char* games; Part part; float x0, y0, x1, y1; float size = 0, mm = 0; uint32_t flags = 0; float down = 0, right = 0, zoom = 1, turn = 0; };
constexpr float kRound = 13, kCross = 26, kPill = 9;
using P = Part;
static const FaceSpot kFace[] = {
    // Wide Screen and New Wide Screen
    {kWide, "fireatk", P::Left, .019f, .583f, .158f, .925f, .055f, kRound, fBand}, {kWide, "fireatk", P::Right, .842f, .583f, .981f, .925f, .055f, kRound, fBand},
    {kWide, "tbridge", P::Left, .019f, .605f, .180f, .885f, .069f, kRound, fBand}, {kWide, "tbridge", P::Right, .825f, .605f, .974f, .885f, .069f, kRound, fBand},
    {kWide, "manhole egg mmouse", P::Left, .019f, .574f, .190f, .940f, .055f, kRound}, {kWide, "manhole egg mmouse", P::Right, .810f, .574f, .981f, .940f, .055f, kRound},
    {kWide, "dkjr", P::Left, .024f, .580f, .198f, .8685f, .047f, kRound}, {kWide, "dkjr", P::Left, .0765f, .8740f, .198f, .9180f, .047f, kRound, 0, -.0105f}, {kWide, "dkjr", P::Left, .0240f, .8450f, .0765f, .9330f, .047f, kRound, 0, -.0105f, 0, .8f},
    {kWide, "bfightn climbern smbn", P::Left, .024f, .580f, .198f, .925f, .047f, kRound},
    {kWide, "mariocm", P::Left, .024f, .610f, .199f, .885f, .061f, kRound},
    {kWide, "stennis", P::Right, .862f, .4980f, .9050f, .5465f, .056f, kRound, 0, .1215f, -.0733f, .85f}, {kWide, "stennis", P::Right, .9110f, .4950f, .9410f, .5475f, .056f, kRound, 0, .0835f, -.1155f, .85f}, {kWide, "stennis", P::Right, .814f, .5475f, .974f, .7075f, .056f, kRound, fOnly},
    {kWide, "stennis", P::Right, .814f, .7085f, .974f, .8610f, .056f, kRound, fOnly}, {kWide, "stennis", P::Right, .8430f, .8640f, .9160f, .9000f, .056f, kRound, 0, -.1125f, -.0723f, .85f}, {kWide, "stennis", P::Right, .9152f, .8530f, .9410f, .9150f, .056f, kRound, 0, -.0723f, -.1155f, .85f},
    {kWide, "tfish mariotj", P::Left, .022f, .607f, .192f, .893f, .069f, kRound}, {kWide, "tfish mariotj", P::Right, .808f, .624f, .980f, .893f, .069f, kRound},
    {kWide, "", P::Left, .026f, .605f, .186f, .885f, .069f, kRound}, {kWide, "", P::Right, .814f, .605f, .974f, .885f, .069f, kRound},
    {kWide, "tbridge", P::Small, .826f, .080f, .9140f, .450f, .047f, kPill}, {kWide, "", P::Small, .826f, .080f, .9095f, .450f, .047f, kPill}, {kWide, "tbridge", P::Tiny, .9140f, .105f, .973f, .395f}, {kWide, "", P::Tiny, .9095f, .105f, .973f, .395f},
    {kWide, "bfightn dkjr climbern smbn manhole mariotj", P::Logo, .030f, .095f, .186f, .315f}, {kWide, "mariocm", P::Logo, .030f, .115f, .186f, .337f}, {kWide, "tfish", P::Logo, .030f, .095f, .186f, .3190f}, {kWide, "", P::Logo, .030f, .110f, .180f, .385f},
    {kWide, "bfightn climbern smbn", P::Art, .022f, .335f, .199f, .585f}, {kWide, "dkjr", P::Art, .025f, .325f, .192f, .592f}, {kWide, "mariocm", P::Art, .025f, .334f, .192f, .608f}, {kWide, "manhole", P::Art, .022f, .345f, .192f, .545f},
    {kWide, "mmouse", P::Art, .035f, .3720f, .166f, .5820f}, {kWide, "popeye stennis", P::Art, .028f, .383f, .178f, .597f}, {kWide, "tfish", P::Art, .024f, .3190f, .1955f, .6035f}, {kWide, "mariotj", P::Art, .022f, .325f, .192f, .595f},
    {kWide, "mariotj", P::Art2, .815f, .4250f, .965f, .6320f},
    // The names above the LCD. Where the face has another colour, they keep a piece of the frame around them
    {kWide, "bfightn", P::Name, 0.3720f, 0.1350f, 0.6380f, 0.2045f, 0, 0, fHard},
    {kWide, "climbern", P::Name, 0.4160f, 0.1350f, 0.5850f, 0.2045f, 0, 0, fHard},
    {kWide, "dkjr", P::Name, 0.3810f, 0.1370f, 0.6300f, 0.2055f, 0, 0, fHard},
    {kWide, "manhole", P::Name, 0.3950f, 0.1370f, 0.6110f, 0.2045f, 0, 0, fHard},
    {kWide, "mariocm", P::Name, 0.3480f, 0.1350f, 0.6540f, 0.2050f, 0, 0, fHard},
    {kWide, "mariotj", P::Name, 0.3270f, 0.1350f, 0.6740f, 0.2045f, 0, 0, fHard},
    {kWide, "smbn", P::Name, 0.3740f, 0.1350f, 0.6320f, 0.2045f, 0, 0, fHard},
    {kWide, "tfish", P::Name, 0.3970f, 0.1370f, 0.6040f, 0.2050f, 0, 0, fHard},
    {kWide, "fireatk", P::Name, 0.4100f, 0.1370f, 0.5920f, 0.2035f, 0, 0, fHard | fClean},
    {kWide, "tbridge", P::Name, 0.3920f, 0.1450f, 0.6070f, 0.2065f, 0, 0, fHard | fClean},
    {kWide, "mmouse", P::Name, .4315f, .1460f, .5665f, .2080f, 0, 0, fDrawn}, {kWide, "popeye", P::Name, .3000f, .1400f, .7000f, .2045f, 0, 0, fDrawn},
    {kWide, "", P::Name, .3000f, .1400f, .7000f, .2045f},
    {kWide, "", P::Base, .026f, .062f, .186f, .935f},
    // Silver and Gold: the names are above a ridge, the buttons below it
    // Judge: each figure beside its button, a little smaller than on the unit; the hammers are not joined to the hands
    {kGold, "judge", P::Left, .0350f, .5200f, .1010f, .6280f, .064f, kRound, fBeside, .0165f, .0040f, .76f}, {kGold, "judge", P::Left, .0945f, .4870f, .1480f, .5505f, .064f, kRound, fBeside, .0303f, -.0087f, .70f}, {kGold, "judge", P::Left, .0350f, .7080f, .0985f, .8040f, .064f, kRound, fFlat | fBeside, .0049f, .0043f, .76f},
    {kGold, "judge", P::Right, .8995f, .5200f, .9620f, .6280f, .064f, kRound, fBeside, .0165f, -.0040f, .76f}, {kGold, "judge", P::Right, .8550f, .4900f, .9120f, .5510f, .064f, kRound, fBeside, .0309f, .0082f, .70f}, {kGold, "judge", P::Right, .9037f, .7080f, .9640f, .8040f, .064f, kRound, fFlat | fBeside, .0049f, -.0060f, .76f},
    {kGold, "judge", P::Left, .1030f, .5500f, .1600f, .5850f, .064f, kRound, fBeside, .010f}, {kGold, "judge", P::Left, .0835f, .5930f, .1800f, .7395f, .064f, kRound, fOnly}, {kGold, "judge", P::Left, .0990f, .7387f, .1620f, .7665f, .064f, kRound, fFine}, {kGold, "judge", P::Left, .0835f, .7665f, .1800f, .9150f, .064f, kRound, fOnly},
    {kGold, "judge", P::Right, .8480f, .5500f, .9000f, .5850f, .064f, kRound, fBeside, .010f}, {kGold, "judge", P::Right, .8210f, .5930f, .9175f, .7395f, .064f, kRound, fOnly}, {kGold, "judge", P::Right, .8420f, .7387f, .9036f, .7665f, .064f, kRound, fFine}, {kGold, "judge", P::Right, .8210f, .7665f, .9175f, .9150f, .064f, kRound, fOnly},
    {kGold, "flagman lion manholeg", P::Left, .038f, .560f, .200f, .9395f, .064f, kRound}, {kGold, "flagman lion manholeg", P::Right, .795f, .560f, .961f, .9395f, .064f, kRound},
    {kGold, "", P::Left, .040f, .545f, .200f, .830f, .075f, kRound}, {kGold, "", P::Right, .795f, .545f, .960f, .830f, .075f, kRound},
    {kGold, "judge", P::Small, .4550f, .7120f, .5690f, .7680f, .052f, kPill, 0, .060f, .0146f}, {kGold, "judge", P::Small, .4550f, .8090f, .5690f, .9290f, .052f, kPill, fFlat | fOnly, 0, .0146f},
    {kGold, "judge", P::Small, .5690f, .7120f, .6760f, .7680f, .052f, kPill, 0, .060f}, {kGold, "judge", P::Small, .5690f, .8090f, .6760f, .9290f, .052f, kPill, fFlat | fOnly},
    {kGold, "judge", P::Small, .6760f, .7120f, .7720f, .7680f, .052f, kPill, 0, .060f, -.0146f}, {kGold, "judge", P::Small, .6760f, .8090f, .7830f, .9290f, .052f, kPill, fFlat | fOnly, 0, -.0146f},
    {kGold, "judge", P::Small, .4745f, .9150f, .5610f, .9380f, .052f, kPill, fFlat | fFine | fBeside, 0, .0146f}, {kGold, "judge", P::Small, .5770f, .9150f, .6715f, .9380f, .052f, kPill, fFlat | fFine | fBeside}, // for how many players
    {kGold, "", P::Small, .4550f, .7120f, .5690f, .7680f, .052f, kPill, 0, .060f, .0146f}, {kGold, "", P::Small, .4550f, .8090f, .5690f, .9290f, .052f, kPill, fFlat | fOnly, 0, .0146f},
    {kGold, "", P::Small, .5690f, .7120f, .6760f, .7680f, .052f, kPill, 0, .060f}, {kGold, "", P::Small, .5690f, .8090f, .6760f, .9290f, .052f, kPill, fFlat | fOnly},
    {kGold, "", P::Small, .6760f, .7120f, .7720f, .7680f, .052f, kPill, 0, .060f, -.0146f}, {kGold, "", P::Small, .6760f, .8090f, .7830f, .9290f, .052f, kPill, fFlat | fOnly, 0, -.0146f},
    {kGold, "helmet lion manholeg", P::Tiny, .240f, .7040f, .440f, .7680f, 0, 0, fFlat, .048f}, {kGold, "helmet lion manholeg", P::Tiny, .240f, .8090f, .440f, .930f, 0, 0, fFlat},
    {kGold, "", P::Tiny, .285f, .7040f, .400f, .7680f, 0, 0, fFlat, .048f}, {kGold, "", P::Tiny, .285f, .8090f, .400f, .930f, 0, 0, fFlat},
    {kGold, "", P::Logo, .050f, .100f, .212f, .300f}, {kGold, "", P::Name, .795f, .110f, .960f, .215f}, {kGold, "", P::Base, .040f, .300f, .200f, .540f},
    // Multi Screen, one LCD above the other
    {kFold, "dkong", P::Left, .046f, .770f, .211f, .948f, .136f, kCross, fSecond}, {kFold, "dkong", P::Right, .785f, .765f, .952f, .948f, .069f, kRound, fSecond},
    {kFold, "dkong2 ghouse", P::Left, .049f, .783f, .211f, .948f, .136f, kCross, fSecond}, {kFold, "dkong2 ghouse", P::Right, .785f, .783f, .946f, .948f, .069f, kRound, fSecond},
    {kFold, "gcliff bsweep", P::Left, .040f, .768f, .222f, .950f, .136f, kCross}, {kFold, "gcliff", P::Right, .780f, .798f, .960f, .948f, .069f, kRound},
    // Zelda: with the three arrows around its cross
    {kFold, "zelda", P::Left, .0475f, .760f, .2100f, .955f, .136f, kCross}, {kFold, "zelda", P::Left, .0280f, .815f, .0480f, .865f, .136f, kCross, fBeside, 0, .0045f, .85f}, {kFold, "zelda", P::Left, .2095f, .815f, .2280f, .865f, .136f, kCross, fBeside, 0, -.0045f, .85f}, {kFold, "zelda", P::Right, .775f, .803f, .963f, .930f, .069f, kRound},
    {kFold, "opanic", P::Left, .046f, .772f, .211f, .925f, .069f, kRound, fSecond}, {kFold, "opanic", P::Right, .785f, .772f, .952f, .925f, .069f, kRound, fSecond},
    {kFold, "sbuster", P::Left, .040f, .803f, .220f, .948f, .069f, kRound}, {kFold, "sbuster", P::Right, .778f, .803f, .960f, .948f, .069f, kRound},
    {kFold, "mickdon", P::Left, .035f, .772f, .222f, .955f, .138f, kCross}, {kFold, "mickdon", P::Right, .775f, .772f, .965f, .955f, .139f, kCross},
    {kFold, "squish", P::Left, .035f, .750f, .222f, .950f, .138f, kCross}, {kFold, "squish", P::Right, .775f, .775f, .966f, .920f, .139f, kCross},
    {kFold, "bjack", P::Left, .034f, .7480f, .227f, .7835f, .055f, kRound, 0, .008f, 0, .76f}, {kFold, "bjack", P::Left, .087f, .7840f, .185f, .8530f, .055f, kRound}, {kFold, "bjack", P::Left, .087f, .8570f, .185f, .9288f, .055f, kRound, 0, -.0135f}, {kFold, "bjack", P::Left, .034f, .9290f, .227f, .9597f, .055f, kRound, 0, -.0195f, 0, .76f},
    {kFold, "bjack", P::Right, .773f, .7480f, .966f, .7835f, .055f, kRound, 0, .008f, 0, .76f}, {kFold, "bjack", P::Right, .820f, .7840f, .918f, .8530f, .055f, kRound}, {kFold, "bjack", P::Right, .820f, .8570f, .918f, .9288f, .055f, kRound, 0, -.0135f}, {kFold, "bjack", P::Right, .773f, .9290f, .966f, .9597f, .055f, kRound, 0, -.0195f, 0, .76f},
    {kFold, "pinball", P::Left, .0600f, .790f, .1900f, .925f, .073f, kRound, fHard}, {kFold, "pinball", P::Right, .8030f, .790f, .9330f, .925f, .073f, kRound, fHard},
    // Pinball: its small buttons and names lie at a slant between lines: each on its own, the names straight below them
    {kFold, "pinball", P::Small, .8300f, .5622f, .8882f, .5938f, .047f, kPill, fHard | fPill | fSecond}, {kFold, "pinball", P::Small, .8300f, .6150f, .8882f, .6464f, .047f, kPill, fHard | fPill | fSecond}, {kFold, "pinball", P::Small, .8300f, .6677f, .8882f, .6993f, .047f, kPill, fHard | fPill | fSecond},
    {kFold, "pinball", P::Small, .7828f, .6050f, .8562f, .6215f, .047f, kPill, fSecond, -.0107f, .0398f, 1, 18.5f}, {kFold, "pinball", P::Small, .7826f, .6560f, .8560f, .6724f, .047f, kPill, fSecond, -.0096f, .0398f, 1, 18.5f}, {kFold, "pinball", P::Small, .7991f, .7073f, .8437f, .7207f, .047f, kPill, fSecond, -.0066f, .0377f, 1, 18.5f},
    {kFold, "pinball", P::Tiny, .9129f, .5963f, .9318f, .6117f, 0, 0, fHard | fPill | fSecond}, {kFold, "pinball", P::Tiny, .9124f, .6490f, .9321f, .6650f, 0, 0, fHard | fPill | fSecond},
    {kFold, "pinball", P::Tiny, .8980f, .6152f, .9452f, .6286f, 0, 0, fSecond, -.0019f, .0008f, 1, 18.5f}, {kFold, "pinball", P::Tiny, .9076f, .6678f, .9373f, .6808f, 0, 0, fSecond, -.0013f, 0, 1, 18.5f},
    {kFold, "pinball", P::Logo, .0712f, .5745f, .1808f, .6500f, 0, 0, fHard}, {kFold, "pinball", P::Second, .800f, .726f, .950f, .785f, 0, 0, fRow | fLine},
    {kFold, "bjack", P::Small, .800f, .545f, .8980f, .728f, .047f, kPill, fSecond}, {kFold, "bjack", P::Tiny, .8980f, .575f, .950f, .692f, 0, 0, fSecond}, {kFold, "bjack", P::Logo, .0715f, .5770f, .1825f, .6500f, 0, 0, fHard},
    {kFold, "gcliff squish zelda", P::Small, .815f, .540f, .8975f, .723f, .047f, kPill}, {kFold, "", P::Small, .815f, .540f, .8975f, .728f, .047f, kPill}, {kFold, "", P::Tiny, .8975f, .560f, .958f, .692f},
    {kFold, "dkong2 ghouse", P::Name, .3670f, .0562f, .6255f, .0984f, 0, 0, fHard | fPill | fClear},
    {kFold, "", P::Name, .3670f, .0562f, .6255f, .0984f, 0, 0, fHard | fPill},
    {kFold, "", P::Logo, .050f, .558f, .205f, .668f},
    {kFold, "bsweep gcliff", P::Art, .040f, .662f, .224f, .779f}, {kFold, "mickdon", P::Art, .034f, .6560f, .223f, .7475f}, {kFold, "sbuster", P::Art, .080f, .725f, .180f, .803f}, {kFold, "zelda", P::Art, .034f, .655f, .226f, .758f},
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
    {kPair, "boxing dkong3 dkhockey", P::Base, .035f, .240f, .140f, .690f}, {kPair, "boxing dkong3 dkhockey", P::Second, .605f, .770f, .640f, .885f}, // the rest of theirs: rounds.cpp
    {kPair, "boxing dkong3 dkhockey", P::Small, .855f, .255f, .922f, .535f, .044f, kPill}, {kPair, "boxing dkong3 dkhockey", P::Tiny, .855f, .545f, .922f, .700f},
    {kPair, "boxing dkong3 dkhockey", P::Logo, .625f, .778f, .862f, .868f, 0, 0, fHard}, {kPair, "dkhockey", P::Name, .160f, .7540f, .3885f, .876f, 0, 0, fHard}, {kPair, "boxing dkong3 dkhockey", P::Name, .158f, .758f, .389f, .880f, 0, 0, fHard},
    {kPair, "", P::Small, .575f, .648f, .732f, .792f, .036f, kPill, fSecond}, {kPair, "", P::Tiny, .305f, .660f, .418f, .792f, 0, 0, fSecond},
    {kPair, "", P::Logo, .543f, .822f, .738f, .934f}, {kPair, "", P::Name, .266f, .818f, .4635f, .930f},
    {kPair, "", P::Base, .225f, .825f, .263f, .930f}, {kPair, "", P::Second, .285f, .652f, .462f, .790f, 0, 0, fTop},
    // Crystal Screen: the metal around the caps counts, they are too small themselves
    {kCrystal, "bfight", P::Left, .028f, .420f, .248f, .890f, .053f, kRound},
    {kCrystal, "", P::Left, .028f, .465f, .248f, .890f, .053f, kRound}, {kCrystal, "", P::Right, .775f, .600f, .955f, .870f, .064f, kRound}, {kCrystal, "", P::Small, .026f, .2850f, .2525f, .412f, .040f, kPill}, {kCrystal, "", P::Tiny, .026f, .140f, .2525f, .2850f},
    {kCrystal, "", P::Logo, .800f, .075f, .930f, .225f}, {kCrystal, "", P::Name, .7485f, .225f, .974f, .588f}, {kCrystal, "", P::Base, .028f, .420f, .248f, .930f},
    // Panorama Screen
    {kPanorama, "dkcirc mmousep", P::Left, .145f, .632f, .345f, .768f, .105f, kRound, fSecond},
    {kPanorama, "dkjrp", P::Left, .1500f, .6425f, .3545f, .7885f, .170f, kCross, fSecond | fFlat},
    {kPanorama, "", P::Left, .145f, .6400f, .3580f, .756f, .169f, kCross, fSecond | fFlat}, {kPanorama, "", P::Right, .652f, .632f, .855f, .768f, .105f, kRound, fSecond},
    {kPanorama, "", P::Small, .4640f, .7938f, .8640f, .9210f, .051f, kPill},
    {kPanorama, "", P::Tiny, .5850f, .9225f, .6500f, .972f, 0, 0, 0, 0, .097f}, {kPanorama, "", P::Tiny, .6650f, .9225f, .7620f, .972f, 0, 0, 0, .042f},
    {kPanorama, "", P::Logo, .132f, .8700f, .2540f, .9455f}, {kPanorama, "mbaway", P::Name, .350f, .6440f, .665f, .7918f, 0, 0, fSecond | fFlat}, {kPanorama, "", P::Name, .350f, .6440f, .665f, .7885f, 0, 0, fSecond | fFlat},
    {kPanorama, "", P::Base, .140f, .812f, .460f, .864f}, {kPanorama, "", P::Second, .350f, .760f, .390f, .786f, 0, 0, fUnder},
    // Super Color
    {kSuper, "ssparky", P::Right, .640f, .742f, .930f, .892f, .145f, kRound, fFlat},
    {kSuper, "", P::Left, .055f, .7400f, .430f, .892f, .225f, kCross, fFlat}, {kSuper, "", P::Right, .545f, .7305f, .930f, .892f, .233f, kCross, fFlat}, {kSuper, "", P::Small, .280f, .908f, .930f, .974f, .068f, kPill},
    {kSuper, "", P::Base, .440f, .740f, .540f, .890f},
    {kSuper, "", P::Name, .200f, .140f, .800f, .1880f, 0, 0, fClear}, {kSuper, "", P::Logo, .070f, .0250f, .2050f, .0830f, 0, 0, fHard},
    // Table Top
    {kTable, "", P::Left, .2185f, .7155f, .2825f, .7865f, .118f, kRound, fKeep}, {kTable, "", P::Left, .1850f, .7865f, .3250f, .8380f, .118f, kRound, fKeep},
    {kTable, "", P::Left, .1040f, .7920f, .1810f, .8240f, .118f, kRound}, {kTable, "", P::Left, .3320f, .7920f, .4090f, .8240f, .118f, kRound}, {kTable, "", P::Right, .669f, .7735f, .812f, .8465f, .118f, kRound, fKeep},
    {kTable, "", P::Small, .495f, .710f, .790f, .7655f, .060f, kPill}, {kTable, "", P::Tiny, .440f, .775f, .570f, .848f},
    {kTable, "", P::Name, .200f, .0180f, .800f, .0960f},
    {kTable, "", P::Base, .585f, .775f, .635f, .835f},
};

// Units that look alike get controllers that look alike: every part of a family has the same place and size, whatever the single one
// of it needs. The boxes hold what any member has around its buttons, in mm from the middle of them, with the large buttons at 13 mm and
// the small ones at 9; ACL and Alarm in hundredths of the width of the unit, from ACL. Measured from the pictures; a game that has more than
// that is laid out on its own.
struct FaceFamily {
    float shape; const char* games;
    gw::RectF left, right;          // x, y: top left; w, h: bottom right. All 0: each game's own
    gw::RectF small, tiny;
    gw::RectF column, tiny_column;  // the small ones below each other; 0: these never are
    float pitch, tiny_pitch;        // between the small ones where they stand in a row; 0: as on the unit
    bool after;                     // ACL and Alarm to the right of the small ones
    float pad;                      // room for a plate around each thumb's part
    std::vector<gw::RectF> solid;   // the left box in detail, with the right one its mirror image; none: all of it
    float most;                     // how large the large buttons may get, in mm, on a whole display
    float letters, plate, name_w, name_h; // height of plain letters and of a plate in mm, 0: drawn names, which fill the box; and the box for the widest
    SDL_FPoint name;                // where its middle should be, as fractions of the display; y 0: in the middle of the free space
    float logo, logo_h; SDL_FPoint logo_at; // width of the logo's plate
    float art; SDL_FPoint art_at;   // a square for the character
    SDL_FPoint pair{}, pair_at[2]{}; // a box of this size instead, for each of two characters or, with one place, for one that is wide
    gw::RectF beside{};             // arrows beside the left part of one of them: room for them, on all
};
static const std::vector<FaceFamily> kFamilies = {
    {kGold, "ball vermin fires helmet", {-11.3f, -16.5f, 8.9f, 9.3f}, {-10.7f, -16.5f, 11.3f, 9.3f}, {-26.5f, -11.1f, 23.2f, 5.7f}, {-3.3f, -7.9f, 11.4f, 4.1f}, {}, {}, 0, 0, false, 0, {{-11.3f, -16.5f, 10.7f, -9.5f}},
        15, 5.2f, 0, 23, 5.4f, {.5f, 0}, 13.5f, 11.8f, {.5f, 0}, 0, {}},
    {kGold, "flagman manholeg lion judge", {-17.6f, -26.7f, 9.5f, 24.4f}, {-9.9f, -26.7f, 17.6f, 24.4f}, {-26.5f, -11.1f, 23.2f, 5.7f}, {-3.3f, -7.9f, 11.4f, 4.1f}, {}, {}, 0, 0, false, 0, {{-17.6f, -26.7f, 5.3f, -20}, {-17.6f, -20, -8, 24.4f}, {-8, -3.6f, 6.4f, .8f}},
        13, 3.6f, 0, 18.2f, 3.8f, {.5f, 0}, 13, 11.3f, {.5f, 0}, 0, {}},
    {kWide, "chef fire octopus pchute popeye tbridge tfish mariotj", {-13.1f, -9.4f, 9.3f, 17.6f}, {-11.3f, -9.4f, 13.1f, 17.6f}, {-22.9f, -4.7f, 22.9f, 8.6f}, {-8, -1.3f, 2.4f, 3.5f}, {-6.7f, -17.9f, 7.9f, 21.7f}, {-2.7f, -8.1f, 2.9f, 3.5f}, 15.8f, 5.2f, false, 0, {{-13.1f, 10, 11.3f, 17.6f}},
        15, 4.8f, 5.6f, 46.5f, 5.8f, {.5f, 0}, 13.5f, 14.3f, {.5f, 0}, 13, {.5f, 0}, {11.5f, 14}, {{.10f, .36f}, {.90f, .36f}}},
    {kWide, "stennis", {-9.4f, -9.4f, 9.3f, 17.6f}, {-23.8f, -20.6f, 9.8f, 20.8f}, {-22.9f, -4.7f, 22.9f, 8.6f}, {-8, -1.3f, 2.4f, 3.5f}, {-6.7f, -17.9f, 7.9f, 21.7f}, {-2.7f, -8.1f, 2.9f, 3.5f}, 15.8f, 5.2f, false, 0, {},
        13, 3.8f, 0, 32, 4.4f, {.30f, .32f}, 12, 12.7f, {.40f, .55f}, 14, {.40f, .84f}},
    {kWide, "egg mmouse fireatk manhole", {-19.8f, -24.9f, 10.2f, 24.4f}, {-10.2f, -24.9f, 19.8f, 24.4f}, {-22.9f, -4.7f, 22.9f, 8.6f}, {-8, -1.3f, 2.4f, 3.5f}, {-6.7f, -17.9f, 7.9f, 21.7f}, {-2.7f, -8.1f, 2.9f, 3.5f}, 15.8f, 5.2f, false, 0, {{-19.8f, -24.9f, -7, 24.4f}},
        13, 3.6f, 4, 21.4f, 4, {.5f, 0}, 12, 12.7f, {.5f, 0}, 12, {.5f, 0}},
    {kWide, "dkjr climbern bfightn smbn mariocm", {-22.3f, -22.7f, 22.6f, 29.8f}, {-9.1f, -8.9f, 9.1f, 15.6f}, {-22.9f, -4.7f, 22.9f, 8.6f}, {-8, -1.3f, 2.4f, 3.5f}, {-6.7f, -17.9f, 7.9f, 21.7f}, {-2.7f, -8.1f, 2.9f, 3.5f}, 15.8f, 5.2f, false, 0, {{-9.6f, -22.7f, 9.9f, 20}, {-22.3f, -9.3f, 22.6f, 9.6f}, {-18.2f, 17, 18.2f, 29.8f}},
        13, 5, 5, 36.5f, 5.1f, {.70f, .33f}, 11, 9.6f, {.60f, .82f}, 0, {}, {14.5f, 10}, {{.875f, .885f}}},
    {kCrystal, "smb climber bfight", {-21.1f, -23, 23.4f, 22.6f}, {-7.6f, -7.6f, 7.3f, 12.4f}, {-25.1f, -5.2f, 24.2f, 5.6f}, {-6.8f, -2.6f, 14, 2.6f}, {}, {}, 0, 0, true, 0, {{-9.8f, -23, 9.8f, 22.6f}, {-21.1f, -8, 23.4f, 14.5f}},
        13, 0, 0, 22, 11.2f, {.83f, .39f}, 11, 9.7f, {.55f, .39f}, 0, {}},
    {kFold, "dkong dkong2 ghouse", {-15.5f, -19.4f, 14.7f, 21.9f}, {-8.7f, -17.1f, 9, 15.7f}, {-21.7f, -4.6f, 21.7f, 8}, {-6.5f, -1.3f, 1.8f, 2.8f}, {-6.8f, -17, 6.7f, 20.2f}, {-2.1f, -7.9f, 2, 2.8f}, 14.9f, 4.6f, false, 2.6f, {},
        13, 0, 5.6f, 27.6f, 5.7f, {.50f, 0}, 10.5f, 9.2f, {.12f, .23f}, 0, {}, {}, {}, {-17.6f, -4, 17.6f, 4}},
    {kFold, "gcliff zelda", {-15.5f, -19.4f, 14.7f, 21.9f}, {-8.7f, -8.4f, 9, 15.7f}, {-21.7f, -4.6f, 21.7f, 8}, {-6.5f, -1.3f, 1.8f, 2.8f}, {-6.8f, -17, 6.7f, 20.2f}, {-2.1f, -7.9f, 2, 2.8f}, 14.9f, 4.6f, false, 2.6f, {},
        13, 0, 5.6f, 27.6f, 5.7f, {.50f, 0}, 10.5f, 9.2f, {.12f, .23f}, 0, {}, {14, 14}, {{.58f, .62f}, {.84f, .37f}}, {-17.6f, -4, 17.6f, 4}},
    {kFold, "bsweep", {-15.5f, -19.4f, 14.7f, 21.9f}, {-8.7f, -17.1f, 9, 15.7f}, {-21.7f, -4.6f, 21.7f, 8}, {-6.5f, -1.3f, 1.8f, 2.8f}, {-6.8f, -17, 6.7f, 20.2f}, {-2.1f, -7.9f, 2, 2.8f}, 14.9f, 4.6f, false, 2.6f, {},
        13, 0, 5.6f, 27.6f, 5.7f, {.50f, 0}, 10.5f, 9.2f, {.12f, .23f}, 0, {}, {18, 10}, {{.56f, .62f}, {.835f, .62f}}},
    {kFold, "opanic", {-10.5f, -8.8f, 9, 17.1f}, {-9.8f, -8.8f, 10.5f, 17.1f}, {-21.7f, -4.6f, 21.7f, 8}, {-6.5f, -1.3f, 1.8f, 2.8f}, {-6.8f, -17, 6.7f, 20.2f}, {-2.1f, -7.9f, 2, 2.8f}, 14.9f, 4.6f, false, 2.6f, {},
        15, 0, 7, 35, 7.2f, {.50f, 0}, 10.5f, 9.2f, {.12f, .23f}, 0, {}},
    {kFold, "sbuster", {-10.5f, -8.8f, 9, 17.1f}, {-9.8f, -8.8f, 10.5f, 17.1f}, {-21.7f, -4.6f, 21.7f, 8}, {-6.5f, -1.3f, 1.8f, 2.8f}, {-6.8f, -17, 6.7f, 20.2f}, {-2.1f, -7.9f, 2, 2.8f}, 14.9f, 4.6f, false, 2.6f, {},
        15, 0, 7, 35, 7.2f, {.50f, 0}, 10.5f, 9.2f, {.5f, .70f}, 0, {}, {13, 13}, {{.11f, .35f}, {.89f, .35f}}},
    {kFold, "squish", {-15.9f, -21.7f, 13.1f, 23}, {-15.4f, -6.8f, 18.2f, 22.2f}, {-21.7f, -4.6f, 21.7f, 8}, {-6.5f, -1.3f, 1.8f, 2.8f}, {-6.8f, -17, 6.7f, 20.2f}, {-2.1f, -7.9f, 2, 2.8f}, 14.9f, 4.6f, false, 0, {},
        13, 0, 6.4f, 32, 6.6f, {.66f, .33f}, 10.5f, 9.2f, {.12f, .23f}, 0, {}},
    {kFold, "mickdon", {-15.9f, -21.7f, 13.1f, 23}, {-15.4f, -6.8f, 18.2f, 22.2f}, {-21.7f, -4.6f, 21.7f, 8}, {-6.5f, -1.3f, 1.8f, 2.8f}, {-6.8f, -17, 6.7f, 20.2f}, {-2.1f, -7.9f, 2, 2.8f}, 14.9f, 4.6f, false, 0, {},
        13, 0, 6.4f, 32, 6.6f, {.66f, .33f}, 10.5f, 9.2f, {.12f, .23f}, 0, {}, {17, 9.6f}, {{.31f, .28f}}},
    {kFold, "pinball", {-11.9f, -12.6f, 11.9f, 18.1f}, {-11.9f, -12.6f, 11.9f, 18.1f}, {-21.7f, -4.6f, 21.7f, 8}, {-6.5f, -1.3f, 1.8f, 2.8f}, {-6.8f, -17, 6.7f, 20.2f}, {-2.1f, -7.9f, 2, 2.8f}, 14.9f, 4.6f, false, 0, {},
        13, 0, 6.4f, 32, 6.6f, {.50f, 0}, 10.5f, 9.2f, {.12f, .23f}, 0, {}},
    {kFold, "bjack", {-16, -24, 16, 25.4f}, {-16, -24, 16, 25.4f}, {-21.7f, -4.6f, 21.7f, 8}, {-6.5f, -1.3f, 1.8f, 2.8f}, {-6.8f, -17, 6.7f, 20.2f}, {-2.1f, -7.9f, 2, 2.8f}, 14.9f, 4.6f, false, 0, {{-16, -24, 16, -17}, {-9.5f, -24, 9.5f, 25.4f}, {-16, 17.6f, 16, 25.4f}},
        13, 0, 5, 21, 5.2f, {.50f, .42f}, 10.5f, 9.2f, {.50f, .60f}, 0, {}},
    {kPair, "mario lboat rshower", {}, {}, {-17.6f, -6.1f, 16.4f, 11.3f}, {-1.1f, -.9f, 6.8f, 4.4f}, {}, {}, 0, 0, false, 0, {},
        15, 0, 0, 27, 6.8f, {.36f, .405f}, 20, 6.3f, {.70f, .405f}, 0, {}},
    {kPanorama, "dkcirc mmousep", {-8.7f, -12.8f, 8.7f, 8.8f}, {-8.7f, -12.8f, 8.7f, 8.8f}, {-32.9f, -17.7f, 32.8f, 13.3f}, {-3.9f, -1.2f, 3.8f, 9.6f}, {}, {}, 0, 0, false, 0, {},
        13, 0, 0, 27, 17, {.5f, 0}, 5.1f, 4.4f, {.0968f, .428f}, 0, {}},
    {kPanorama, "popeyep mbaway snoopyp", {-15.9f, -14.1f, 15.9f, 6.7f}, {-9.5f, -12.5f, 11.2f, 8.8f}, {-32.9f, -17.7f, 32.8f, 13.3f}, {-3.9f, -1.2f, 3.8f, 9.6f}, {}, {}, 0, 0, false, 0, {},
        13, 0, 0, 27, 17, {.5f, 0}, 5.1f, 4.4f, {.0968f, .428f}, 0, {}},
    {kPanorama, "dkjrp", {}, {}, {-32.9f, -17.7f, 32.8f, 13.3f}, {-3.9f, -1.2f, 3.8f, 9.6f}, {}, {}, 0, 0, false, 0, {},
        13, 0, 0, 27, 17, {.5f, 0}, 5.1f, 4.4f, {.0968f, .428f}, 0, {}},
    {kTable, "mariocmt", {}, {}, {-20.6f, -2.5f, 18.6f, 5.6f}, {-5, -1, 4.3f, 8.6f}, {}, {}, 0, 0, false, 0, {},
        13, 0, 0, 54, 12.3f, {.5f, 0}, 0, 0, {}, 0, {}},
    {kSuper, "cgrab ssparky", {}, {}, {-36.9f, -5.4f, 38.3f, 10.3f}, {}, {}, {}, 0, 0, false, 0, {},
        13, 0, 0, 42, 6.2f, {.32f, .42f}, 8.6f, 7.8f, {.56f, .66f}, 0, {}},
};

// The widest LCD of each shell, width by height: how much room is left beside it is the same for all of one family then.
static float widest_lcd(float shape) { return shape == kGold ? 1.5748f : shape == kWide ? 1.5723f : shape == kCrystal ? 1.6639f : shape == kPanorama ? 1.9194f : 0; }
