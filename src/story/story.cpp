#include "safira/story.hpp"

#include <iterator>
#include <limits>

namespace safira {
namespace {

// The order of the stops is part of the save format. Two investigations and
// two optional projects can be completed in either order.
enum StopId {
    Returns, CountJars, Courtyard, Bread, School, Relay, LightTable, Original,
    Deed, Margin, Tea, LoadingBay, Crew, Scales, Reconcile,
    Ticket, Beacon, Register, Bus, Reckoning, Trustees, Keepsake,
    Board, NightSky, Whistle, LastBoat, Reach, Prototype, Trial, Keepers,
    Hearing, Vote, Partners, Audit, Passes, Taps, Compact, Cup, File, Done
};

enum Decision {
    Notice = 1, CoSign = 2, SchoolTeam = 4, PortFirst = 8,
    Delegate = 16, Statement = 32, TapsFirst = 64,
    Auditor = 128, Sailors = 256, Neighbours = 512, Joint = 1024
};

enum Evidence {
    Inspected = 1, HasDeed = 2, HasWeights = 4, HasTicket = 8,
    HasFare = 16, HasRota = 32, Presented = 64
};

struct Stop {
    Site site;
    const char* title;
    const char* task;
    int pay;
    int reputation;
    int evidence{};
};

constexpr Stop stops[] = {
    {Site::Depot,       "A cup for the road",      "Meet Nabil",              0, 0},
    {Site::Fountain,    "The empty chain",         "Witness a delivery",     80, 1, Inspected},
    {Site::Mosque,      "The trustee",             "Meet Mariam outside",    75, 0},
    {Site::Bakery,      "On the bread round",      "Recruit the bakers",    105, 1},
    {Site::School,      "Little pitchers",         "Organize a relay",      105, 1},
    {Site::Fountain,    "The tally stick",         "Check the shortfall",   120, 1},
    {Site::Printshop,   "A fly in the ink",        "Compare the slips",     130, 1},
    {Site::Depot,       "One good copy",           "Find the original",     145, 1},

    {Site::Archive,     "The leaf out of place",   "Read the endowment",    115, 1},
    {Site::Library,     "In the margin",           "Find the public copy",   95, 0},
    {Site::TeaHouse,    "Three glasses of mint",   "Hear the trustee",      100, 1, HasDeed},
    {Site::Warehouse,   "Blue mouths",             "Check the racks",        95, 0},
    {Site::Pier,        "The night gang",          "Find a witness",        105, 1},
    {Site::Bridge,      "The crossing weight",     "Compare cargo weights", 135, 1, HasWeights},
    {Site::Council,     "Twenty-one",              "Reconcile the ledgers", 140, 1},

    {Site::Terminal,    "Water for free",          "Try the cup stand",     100, 0, HasTicket},
    {Site::Lighthouse,  "The other passenger",     "Interview Amal",        110, 1},
    {Site::Museum,      "The harbor clock",        "Identify a sailing",    130, 1},
    {Site::Station,     "A missing line",          "Check the night bus",    95, 0},
    {Site::Warehouse,   "The price of a name",     "Question Salim",        180, 2},
    {Site::Mosque,      "In the courtyard",        "Call in the trustees",   85, 1},
    {Site::Depot,       "The red pencil",          "Talk with Nabil",         0, 0},

    {Site::Depot,       "A place at the table",    "Plan the hearing",        0, 0},
    {Site::Observatory, "People who work late",    "Map a shared ride",     115, 1},
    {Site::Stadium,     "The second whistle",      "Set a sailing time",    140, 1},
    {Site::Pier,        "Room aboard",             "Get a fare guarantee",  155, 2, HasFare},
    {Site::Clinic,      "One hand free",           "Walk the queue",         95, 1},
    {Site::Workshop,    "A question of reach",     "Choose a tap design",   120, 1},
    {Site::Garden,      "Wet shoes",               "Test the new stand",    110, 1},
    {Site::Souk,        "A rota of strangers",     "Pair the keepers",      150, 2, HasRota},

    {Site::Council,     "The empty seat",          "Present your evidence", 160, 2, Presented},
    {Site::Council,     "On the record",           "Choose a proposal",       0, 0},
    {Site::Council,     "Whose keys?",             "Choose the signers",      0, 0},
    {Site::Archive,     "Glass and paper",         "Open the register",     160, 2},
    {Site::Terminal,    "The late sailing",        "Issue the passes",      160, 2},
    {Site::Garden,      "Keys on blue cord",       "Train the keepers",     160, 2},
    {Site::Orchard,     "A table under the figs",  "Set up the pilot",      160, 2},
    {Site::Fountain,    "The cup on its chain",    "Meet Huda",             120, 1},
    {Site::Depot,       "The eighth signature",    "File the last slip",    250, 3}
};
static_assert(std::size(stops) == Done);

constexpr const char* chapters[] = {
    "1 / The Eighth Signature", "2 / Two Sets of Footprints",
    "3 / The Price of a Cup", "4 / A Seat on the Ferry", "5 / In Trust"
};
constexpr const char* endings[] = {
    "", "The Open Register", "The Last Boat Home", "Keepers of the Keys", "Under the Fig Trees"
};

constexpr int nextLine = -1;
constexpr int tryAgain = -2;
struct Reply {
    const char* label{};
    int to{nextLine};
    int decision{};
};
struct Line {
    const char* speaker;
    const char* text;
    Reply first{}, second{}, third{};
};
struct Scene {
    int exit;
    std::vector<Line> lines;
};

// Returning to a question reveals a clue. No choice depends on timing, the
// player's finances, a particular vehicle, or having heard audio.
Scene cupAndChain(const Story& s) {
    switch (s.stage) {
    case Returns:
        return {CountJars, {
            {"Nabil", "As-salamu alaykum, Layla. Seven slips in the returns tray. Seven days of water for the sabil. Look at the signature."},
            {"Layla", "Wa alaykum as-salam. Amina Darzi. My mother signed for these?"},
            {"Nabil", "That's what the invoices say."},
            {"Layla", "Nabil, we buried her two winters ago."},
            {"Nabil", "I know. I carried her. Here, take a blank eighth slip to the fountain. Witness today's load yourself. Shall I alert the other drivers?",
                {"Yes. Circulate a warning about copies.", CountJars, Notice},
                {"Keep the slips here until we know more.", CountJars}}
        }};
    case CountJars:
        return {Courtyard, {
            {"Sabil Fountain", "A little brass cup clinks against the stone. Someone has tied its chain in a tight knot to keep it off the ground."},
            {"Huda", "Mind the gap there. A crack right down the tank. Forty years I kept it sound. One week into retirement and the thing misses me."},
            {"Layla", "A van's pulling away. Four blue jars on the steps. My slip says twelve."},
            {"Huda", "Four, every day since the crack. Four will do till the queue turns the corner. Then I start apologizing."},
            {"The eighth slip", "Layla crosses out TWELVE, writes FOUR and signs her own name. There's a space for another witness.",
                {"Ask Huda to sign beside me.", Courtyard, CoSign},
                {"Keep Huda out of the paperwork.", Courtyard}}
        }};
    case Courtyard:
        return {Relay, {
            {"Al-Nur Mosque", "After prayer, Layla slips her shoes back on and heads into the courtyard. Mariam is easing a bicycle chain back on its wheel."},
            {"Mariam", "Hold the saddle, would you? I'm the trustee you're looking for. Let me wash this grease off before I touch that."},
            {"Layla", "I know the water is a gift. Who pays for the jars?"},
            {"Mariam", "Zaynab the sailmaker left her warehouse as a waqf. Its rent keeps the fountain free. Her charity goes on, long after her last stitch."},
            {"Mariam", "While Huda's crew fixes the tank I approved four jars here and eight for people stuck at the docks. I never approved billing all twelve to the steps."},
            {"Layla", "Someone copied my mother's name. I'll follow the jars. First we need more water at the steps."},
            {"Mariam", "I have a reserve of sealed flasks and two offers to carry them. Who should I call?",
                {"The bakers. They know every doorstep.", Bread},
                {"The school. Their relay can run all day.", School, SchoolTeam}}
        }};
    case Bread:
        return {Relay, {
            {"Idris", "Set the flasks next to the bread baskets. No, the other side. You want to drink bathwater?"},
            {"Layla", "Your runners can reach the long end of the queue. What about the people who can't stand in it?"},
            {"Idris", "See the white thread on some baskets? Those customers can't come to us. We walk their bread up. We'll do the same with the flasks."},
            {"Layla", "One more white thread for the tailor over the arch. He'll say he's fine. Ask him to mend a button while you're there."}
        }};
    case School:
        return {Relay, {
            {"Olive School", "A dozen parents wait with carts. On the playground wall, someone has drawn every turn to the fountain in chalk."},
            {"Ms. Rana", "We can send a pair of parents with each cart. A green card in the window for a full cart, a red card for an empty one."},
            {"Sami", "From the upstairs window they both look gray. Can't we cut one like the moon?"},
            {"Layla", "Full circles out. Crescents back. Show me how to cut six at once."}
        }};
    case Relay:
        return {LightTable, {
            {"Sabil Fountain", s.flags & SchoolTeam
                ? "A paper moon turns in a high window. Two parents pass down flasks before Huda has to call for them."
                : "White threads flutter on the carts. A tailor sends back a card of buttons and a note. 'Tell her I'm fine.'"},
            {"Huda", s.flags & CoSign
                ? "My name's beside yours now. So here's my tally stick to back us both up. One notch per jar."
                : "You spared my hand the writing. I've been keeping count my own way. Look at the notches on this stick."},
            {"Layla", s.puzzle
                ? "The invoices claim twelve a day. Only four a day came here. Eight to trace, seven days in a row. Leave today's slip out."
                : "Twelve a day on each of the seven old invoices. Four a day on Huda's tally. How many jars must I trace away from the steps?",
                {"28 jars", tryAgain}, {"56 jars"}, {"84 jars", tryAgain}},
            {"Huda", "Fifty-six. If the port got all of them, why put a dead woman's name on the slips? Dalia at the print shop has a good eye for copies."}
        }};
    case LightTable:
        return {Original, {
            {"Dalia", "Seven slips, seven different dates. Let's put two on my light table. Ah. Your mother used to put the dot of the i up in the rafters."},
            {"Layla", s.puzzle
                ? "A practiced signature might have the same high dot. A coffee stain never lands in exactly the same place twice."
                : "The dates differ. Her dot sits high on each page. Even the tiny brown splash under her name lines up, drop for drop. What ties them to one original?",
                {"Her handwriting", tryAgain}, {"The dates", tryAgain}, {"The splash"}},
            {"Dalia", "Even the splash is made of printer dots. Someone put a scan of one old receipt into the signature box on all seven invoices."},
            {"Dalia", s.flags & Notice
                ? "Your warning got around. A driver remembers spilling that coffee on the winter run. He called Nabil."
                : "I'll keep this between us. See the tip of a snowflake under the splash? Dispatch used that paper one winter."}
        }};
    case Original:
        return {Deed, {
            {"Nabil", "Found it. Your mother's last winter route. See? The paper's still puckered where the coffee hit."},
            {"Layla", "There's a note on the back. 'Red pencil in the visor. For the next driver.' I wore that pencil down to half a thumb."},
            {"Nabil", "That van went to Salim when the warehouse took over hauling. Their office got our old scans for the handover."},
            {"Layla", "Two questions. Could Mariam send water to the docks under Zaynab's terms? And did all fifty-six jars get there?",
                {"Read the deed, then trace the cargo.", Deed},
                {"Trace the cargo, then read the deed.", LoadingBay, PortFirst}}
        }};
    default: return {Done, {}};
    }
}

Scene twoLeads(const Story& s) {
    switch (s.stage) {
    case Deed:
        return {Margin, {
            {"City Archive", s.marks & HasWeights
                ? "Layla lays the weighbridge report beside Zaynab's deed. Five jars a day to the pier. Was even that allowed?"
                : "The binding smells of leather and salt. Inside, a pressed leaf has left its veins on the page."},
            {"Yunus", "Council sent me to help. Yunus, public accounts. Now, the lady gave the income of the Sailcloth Warehouse to maintain a sabil in the square."},
            {"Layla", "There's a little sewing needle drawn after 'square'. And one at the foot of the page."},
            {"Yunus", "She was a sailmaker. Her mark, perhaps?"},
            {"Layla", "She mended a tear along the bottom. There's writing under the patch. We need a copy from before the repair."},
            {"Yunus", "The library keeps a set of photographs. Be careful with the drawer. It'll take a fingertip."}
        }};
    case Margin:
        return {Tea, {
            {"Public Library", "Through the magnifier, Layla traces the pair of needles. A matching pair of fish links two passages on the next leaf."},
            {"Layla", s.puzzle
                ? "Needle to needle, fish to fish. The symbols link lines too far apart to read as one."
                : "The needles appear as a pair, just like the fish. What was Zaynab doing?",
                {"Signing as a witness", tryAgain}, {"Pointing to a footnote"}, {"Counting tenants", tryAgain}},
            {"Zaynab's note", "'When the cistern fails, bring water to the wayfarer wherever the road holds them. Let no coin stand between a thirsty mouth and the cup.'"},
            {"Yunus", "There's a spare print. Take it to Mariam. If you find her at the tea house, ask about the third glass."}
        }};
    case Tea:
        return {s.marks & HasWeights ? Reconcile : LoadingBay, {
            {"Mariam", "Mint? One for you, one for me. Leave that third glass. My sister's parking the ambulance."},
            {"Layla", "I thought Yunus had sent me to uncover a family secret."},
            {"Mariam", "He loves to tease. The first time he came here he thought I was drinking all three."},
            {"Mariam", "There it is, the line I remembered from school. 'Wherever the road holds them.' Our porters sometimes wait ten hours for a ship."},
            {"Layla", s.marks & HasWeights
                ? "Then the pier qualifies. Why did three jars a day never cross the bridge? Yunus can help us add this up."
                : "Then the pier qualifies. Now I need to see what went on the truck."}
        }};
    case LoadingBay:
        return {Crew, {
            {"Sailcloth Warehouse", "Bolts of canvas hang like quiet sails. In a rack by the door eight wet rings mark the floor."},
            {"Salim", s.flags & Notice
                ? "Your warning cost me a morning's work. Every driver stopped to check his papers. Well, did you find a thief?"
                : "I thought it was your mother coming up the stairs. You have her uneven step."},
            {"Layla", "I want to see the load sheet, Salim."},
            {"Salim", "Eight blue jars out every morning to the waterfront. Count the rings. Someone ought to thank us for a change."},
            {"Layla", "Someone did. With my mother's signature."},
            {"Sailcloth Warehouse", "Salim's pencil breaks. He turns back to his desk. A docker behind him touches a finger to her lips, then points toward Lantern Pier."}
        }};
    case Crew:
        return {Scales, {
            {"Nora", "Nora, night gang. I'm new. Three months on the sling, no permanent shift yet. You ask me out loud about Salim and it'll stay that way."},
            {"Layla", "I can use the public records. I need to know which ones to ask for."},
            {"Nora", "His truck comes over Customs Bridge with five jars. Always five. Same empty truck goes back. There's a weighbridge in each lane."},
            {"Nora", "You can leave me out, or I can ask our elected delegate to repeat the count at the hearing. She'll speak for all of us.",
                {"Use only public records. Keep it quiet.", Scales},
                {"Invite your delegate to testify.", Scales, Delegate}}
        }};
    case Scales:
        return {s.marks & HasDeed ? Reconcile : Deed, {
            {"Customs Bridge", "The truck crosses twice a day. Same driver. No other cargo. Each blue jar weighs ten kilos full, handle and all."},
            {"Weight log", s.puzzle
                ? "Subtract the empty truck's 1,400 kg from 1,450 kg. Divide the difference by ten for the jars."
                : "For seven days the outbound weight reads 1,450 kg. Empty on return, 1,400 kg. How many full jars went over the bridge each day?",
                {"Five jars"}, {"Eight jars", tryAgain}, {"Ten jars", tryAgain}},
            {"Layla", s.marks & HasDeed
                ? "Five, just as Nora told me. Zaynab would've allowed every one. Time to take these numbers to Yunus."
                : "Five, just as Nora told me. I need the terms of that waqf before I ask where the rest went."}
        }};
    case Reconcile:
        return {Ticket, {
            {"Yunus", "I used to think my worst headache would be how many pencil sharpeners the council buys."},
            {"Layla", "Busy month for pencils. Look at these."},
            {"Accounts office", s.puzzle
                ? "Eight minus five leaves three unaccounted for every day. Seven days of three."
                : "Of the eight jars a day loaded for the port, five reached the pier. Over the seven invoices how many went somewhere else?",
                {"Three jars", tryAgain}, {"Twenty-one jars"}, {"Thirty-five jars", tryAgain}},
            {"Yunus", "Twenty-one. And look, a stop on the route before the bridge. Ferry Terminal. They opened a water stand there a week ago."},
            {"Layla", "If they're giving the water away, they may be doing exactly what Zaynab asked."}
        }};
    default: return {Done, {}};
    }
}

Scene otherPassenger(const Story& s) {
    switch (s.stage) {
    case Ticket:
        return {Beacon, {
            {"Ferry Terminal", "Three blue jars behind a row of cups. In fresh white paint, WATER FREE. Under it, a much smaller line. CUP HIRE ONE."},
            {"Layla", "I brought my own cup. May I fill it?"},
            {"Attendant", "Sorry, miss. Everyone buys one of ours. Here, my treat. Don't lose the paper tab."},
            {"Layla", "There's a little boat on the tab. And two holes along the edge."},
            {"Attendant", "Ask Captain Amal about that. She's helping with the beacon. If you see her, tell her I need a seat on Thursday."}
        }};
    case Beacon:
        return {Register, {
            {"Amal", "Hold this end of the lens cloth. Easy. Costs more than your van. Sorry, I know who you are. Amina used to take me out to practice parking."},
            {"Layla", "Did she make you park between two stacks of egg cartons too?"},
            {"Amal", "Twice. She never said they were empty. Look, that's a crew tab you have. The boat stamp means a prepaid crossing. Two holes means the last run."},
            {"Layla", "I checked the timetable. The last ferry's at nine."},
            {"Amal", "The last listed one. I take a little launch later. The museum keeps the harbor log on public display. Look for two short horn calls."}
        }};
    case Register:
        return {Bus, {
            {"Maritime Museum", "A retired watchkeeper still moves tiny brass boats along the wall as the launches go by. Layla finds last week's page in his book."},
            {"Watchkeeper", "Listen. Even with a fog like milk, I could tell them apart. Two shorts for Amal. I keep that clock ten minutes fast for the tide gate."},
            {"Harbor log", s.puzzle
                ? "Amal's two short calls are logged at 23.40. The clock was ten minutes ahead of the real time."
                : "The page reads '21.10 long, 23.40 short short, 23.50 long'. The clock runs ten minutes fast. When did Amal actually leave?",
                {"21.00", tryAgain}, {"23.50", tryAgain}, {"23.30"}},
            {"Layla", "Half past eleven. That's when the bus used to bring the night gang home."},
            {"Watchkeeper", "My daughter used to drive that bus. She works the ticket window now at East Station. Ask her why."}
        }};
    case Bus:
        return {Reckoning, {
            {"Zahra", "A bridge bearing went bad on the far bank. Walkers and cars can pass. A bus that heavy can't. Repairs are six weeks out."},
            {"Layla", "And the night gang?"},
            {"Zahra", "My boy walked all the way round the bay one night. Four hours. Blisters like almonds. Then Salim found a way to pay Amal."},
            {"Layla", "People on this bank are buying him a ride every time they're thirsty."},
            {"Zahra", "Oh. He said there was a collection. I gave to it."}
        }};
    case Reckoning:
        return {Trustees, {
            {"Sailcloth Warehouse", "Salim has sharpened his pencil down to the paint. A stack of paper boats sits between his elbows."},
            {"Layla", "Three jars a day at the terminal. A fee for every cup. Tickets for Amal's late run. Show me how the money moves."},
            {"Salim", "It's all here. Every coin, even my own. Someone had to get those kids home. The emergency fund takes a month to answer a letter."},
            {"Salim", "If I listed the terminal on the invoice, Mariam would send someone to check the stand. I made it look like everything went to the square."},
            {"Layla", "So you put her name on a lie."},
            {"Salim", "I picked a scan from the old route. Didn't even look at the name. That's the ugly part. I knew her. I didn't even look."},
            {"Layla", "I stood in the kitchen the day she died trying to remember how she wrote my name. Now I'm carrying hers around on something she didn't do."},
            {"Salim", "I'll sign a correction. You have the ledger. Will you take a written statement too, or shall I say it in the room?",
                {"Write it now. I'll read it at the hearing.", Trustees, Statement},
                {"Come and answer the questions yourself.", Trustees}}
        }};
    case Trustees:
        return {Keepsake, {
            {"Al-Nur Mosque", "Shoes line the courtyard wall. A girl skips from pair to pair, finding the one that belongs to her grandfather."},
            {"Mariam", "We've stopped the cup fee. All three jars stay at the terminal. A refund desk opens there tomorrow. Salim's off accounts pending review."},
            {"Layla", "What happens to the boat?"},
            {"Mariam", "The dock owners will cover a few trips. After that we need a separate fare fund. The waqf belongs to the purpose Zaynab set for it."},
            {"Layla", "My mother called that an amanah. A trust. She used to hand me the keys with both hands, even when it was just the post box."},
            {"Mariam", "It was an amanah when you asked me for proof too. Bring me that eighth slip at the hearing. First, Nabil has something of hers for you."}
        }};
    case Keepsake:
        return {Board, {
            {"Nabil", "Had the van in to clean. The visor lining came loose. Found a little collection."},
            {"Dispatch desk", "Seven red pencils. Several too short to hold. On the paper band around them, one word in Amina's hand. LAYLA."},
            {"Layla", "I thought I'd have to keep the receipt."},
            {"Nabil", "You can keep them all."},
            {"Dispatch desk", "Nabil finds work to do outside. For a while Layla just sits there, turning the little pencils over in her palm."}
        }};
    default: return {Done, {}};
    }
}

Scene projectBoard(const Story& s) {
    if (s.marks & HasFare) {
        return {Hearing, {
            {"Nabil", "One signed fare guarantee. Want to organize the water keepers too? Both agreements together could put the crews and the neighbors on the same board.",
                {"Yes. Begin at Palm Clinic.", Reach},
                {"Take the fare plan to the hearing.", Hearing}}
        }};
    }
    if (s.marks & HasRota) {
        return {Hearing, {
            {"Nabil", "Two shifts of water keepers. With a fare agreement too we could give both groups a seat. Up for the night route?",
                {"Yes. Start with the observatory.", NightSky},
                {"Take the tap plan to the hearing.", Hearing}}
        }};
    }
    return {Hearing, {
        {"Dispatch board", "An independent audit and open register are on the council's agenda. Two blank spaces remain for local proposals."},
        {"Nabil", "We can go straight to the hearing for the audit. Or organize a fare pool, volunteer tap keepers, even both. Once the hearing starts the agenda closes.",
            {"Arrange the night crossing.", NightSky},
            {"Organize a team for the taps.", Reach, TapsFirst},
            {"Go now. Ask for the public audit.", Hearing}}
    }};
}

Scene projects(const Story& s) {
    switch (s.stage) {
    case Board: return projectBoard(s);
    case NightSky:
        return {Whistle, {
            {"Hill Observatory", "A card table stands under the dome. Tea, biscuits, and a telescope small enough to fit in a lunch box."},
            {"Farah", "Astronomers? No, love. We clean the place. I do get to borrow that little scope sometimes to look for the new moon."},
            {"Layla", "Could your employer put the late taxi budget toward a launch instead?"},
            {"Farah", "Eight of us at the same stop would make that cheaper. We reach the dock at 23.20. You'll need another group if you want the full boat paid for."},
            {"Farah", "Try the stadium stewards. And if you meet my sister on the gate, tell her I still want my casserole dish back."}
        }};
    case Whistle:
        return {LastBoat, {
            {"Atlas Stadium", "The stewards play five-a-side in the empty stands with a ball of tightly rolled socks. A second whistle calls them to the gate."},
            {"Iman", "Tell my sister it's in the oven. Twelve stewards, all ready to go at 23.05. Give us twenty minutes to walk to the pier."},
            {"Layla", s.puzzle
                ? "The stewards reach the pier at 23.25. Everyone needs another five minutes to board. The channel closes at 23.35."
                : "Cleaners arrive at 23.20, stewards at 23.05 plus twenty minutes. Boarding takes five minutes. We must leave before 23.35. Which sailing works?",
                {"23.25", tryAgain}, {"23.30"}, {"23.40", tryAgain}},
            {"Iman", "Half eleven. Good. The stadium manager agrees to pool fares if the guard lets us leave by the east gate. I'll have a word."}
        }};
    case LastBoat:
        return {s.marks & HasRota ? Hearing : Board, {
            {"Amal", "Eight cleaners, twelve stewards, ten porters. Thirty fares from the employers. My launch holds thirty-four, so I have a bench for standby too."},
            {"Layla", "Write the names of the employers on the guarantee. Keep the passenger list with you. The council can have numbers."},
            {"Amal", "Six weeks of crossings. A seat home for every shift. It's a good start. Will you tell the room how you got here?"},
            {"Layla", "With two sisters who miss each other and a very patient casserole."}
        }};
    case Reach:
        return {Prototype, {
            {"Palm Clinic", "A woman in a wheelchair holds a paper cup between her knees. Two tiny teeth marks crease the rim."},
            {"Safiya", "Try this. Hold a cup in one hand, my bag in the other. Now turn that lovely polished brass wheel."},
            {"Layla", "I'd have to put something down."},
            {"Safiya", "Or use your teeth. I design kitchens. We solve this problem ten times a week. Ask the workshop for a lever I can press with my elbow."},
            {"Safiya", "And make it low. I'll meet you at the garden tap for the trial. Bring a mop."}
        }};
    case Prototype:
        return {Trial, {
            {"Huda", "The old tank is sealed. While we wait for the water test, let's see about this tap."},
            {"Workshop bench", s.puzzle
                ? "Safiya needs a control in reach of a seated elbow. The spring should close the valve as soon as she moves away."
                : "Safiya must fill a cup seated, hands full. The tap must shut itself off if she moves. Which fitting should Huda test?",
                {"Low twist valve", tryAgain}, {"High pull chain", tryAgain}, {"Low spring lever"}},
            {"Huda", "I'll make the spring light. My fingers aren't what they were either. Now where did I put the bucket?"}
        }};
    case Trial:
        return {Keepers, {
            {"Jasmine Garden", "Safiya presses once and fills her cup. She releases the lever. A thin stream runs straight down the front of Huda's shoes."},
            {"Huda", "Any more specifications, madam?"},
            {"Safiya", "Yes. Dry shoes for the plumber."},
            {"Jasmine Garden", "Huda shifts a washer. This time the flow stops clean. They pass the cup down the line until everyone has had a turn."},
            {"Safiya", "Good. Now who will jiggle that washer when you're on holiday? The vendors at the souk already work in pairs."}
        }};
    case Keepers:
        return {s.marks & HasFare ? Hearing : Board, {
            {"Silk Souk", "Three volunteers lay their keys on a strip of blue cloth. Each can cover one shift. Morning needs a pair to clean and check the tap. Evening needs one."},
            {"Shift book", s.puzzle
                ? "Rafi can do only mornings. Maha can do only evenings. Lina has to join Rafi for the two-person check."
                : "Lina can do either shift. Rafi opens his stall at noon and must stay till dark. Maha is at school all morning. Who checks the tap together in the morning?",
                {"Lina and Rafi"}, {"Maha and Rafi", tryAgain}, {"Maha and Lina", tryAgain}},
            {"Huda", "Lina with Rafi, Maha to close. Look at that. First day of retirement I've actually believed in."}
        }};
    default: return {Done, {}};
    }
}

int outcome(int flags) {
    if (flags & Joint) return 4;
    if (flags & Neighbours) return 3;
    if (flags & Sailors) return 2;
    if (flags & Auditor) return 1;
    return 0;
}

Scene proposals(const Story& s) {
    const Reply audit{"Independent audit and open register.", Audit, Auditor};
    const Reply boat{"Choose the crew panel and fare pool.", Passes, Sailors};
    const Reply keys{"Choose the neighborhood tap keepers.", Taps, Neighbours};
    if ((s.marks & (HasFare | HasRota)) == (HasFare | HasRota)) {
        return {Audit, {
            {"Yunus", "One pilot can get a council officer this year. A joint board could run both services with separate accounts, but the members would have to give their time freely."},
            {"Mariam", "Layla, the floor is yours. Which form of oversight should we put to the vote?",
                audit, {"Choose a single community panel.", Partners},
                {"Try a joint board with separate books.", Compact, Joint}}
        }};
    }
    if (s.marks & HasFare) {
        return {Audit, {
            {"Mariam", "We can fund a year of outside review or appoint the night crews to oversee the new fare pool. The corrected water accounts will be public either way.",
                audit, boat}
        }};
    }
    if (s.marks & HasRota) {
        return {Audit, {
            {"Mariam", "We can fund a year of outside review or put a keeper in charge of each water stand, with monthly checks. The corrected accounts will be public either way.",
                audit, keys}
        }};
    }
    return {Audit, {
        {"Layla", "Our neighbors should be able to check every slip as easily as I did. I move for a public register and a full year of independent review.", audit}
    }};
}

Scene inTrust(const Story& s) {
    switch (s.stage) {
    case Hearing:
        return {Vote, {
            {"Council chamber", s.flags & Statement
                ? "Salim's seat is empty. Layla unfolds his statement and reads the whole thing, including the part where he admits he never looked at the name."
                : "Salim leaves his seat and stands at the microphone. For the first time he says the name out loud. Amina Darzi. Then he tells them everything."},
            {"Huda", s.flags & CoSign
                ? "I counted four jars on the steps and put my name on the eighth slip beside hers. Here it is."
                : "I made a notch every time I took a jar off that van. Count them yourselves."},
            {"Council clerk", s.flags & Delegate
                ? "The dockers' delegate confirms the count of five. The crew have requested a permanent seat at future hearings."
                : "The weighbridge record confirms the count of five. The minutes will identify no individual worker."},
            {"Mariam", "I authorized the change by telephone and never entered it in the book. I owe you that much of the truth too."},
            {"Yunus", "The missing twenty-one jars went to travelers, just as Zaynab wanted. Why must the stand repay anyone?"},
            {"Layla", s.puzzle
                ? "Zaynab allowed water on the road. Her note forbids a coin between a thirsty mouth and the cup. At the terminal, even my own cup was refused."
                : "I set the printed footnote and the little boat tab beside the eighth slip. Which fact matters for the refunds?",
                {"The water crossed district lines.", tryAgain},
                {"Everyone had to pay to use a cup."},
                {"The sailing ran too late.", tryAgain}},
            {"Yunus", "The compulsory fee breached the terms. Refunds and a correction on every invoice, all seven. The port contractor has agreed to cover both from its own funds."},
            {"Layla", "Please strike my mother's name from those invoices. Keep her original in the book."}
        }};
    case Vote: return proposals(s);
    case Partners:
        return {Passes, {
            {"Layla", "One panel with a paid officer. Which of the two needs the post more?",
                {"The night crews. Back the fare pool.", Passes, Sailors},
                {"The neighbors. Back the tap keepers.", Taps, Neighbours}}
        }};
    case Audit:
        return {Cup, {
            {"City Archive", "The first page of the open register lies under glass. Across the top, a careful correction in red. WITNESS UNKNOWN. A second line names the independent reviewer."},
            {"Yunus", "Passed by one vote. People would rather open something with a ribbon. Come and see our first visitor."},
            {"Layla", "Zahra?"},
            {"Zahra", "They gave me back my collection money. I'm starting a proper one. You'd be surprised how many people will give if they can see the figures."},
            {"Yunus", s.marks & HasFare
                ? "Amal's guarantee covers six weeks. Your figures should help Zahra keep it going after that."
                : "Amal can only run three nights for now. Zahra's working on the others. She brought me a pencil sharpener."}
        }};
    case Passes:
        return {Cup, {
            {"Ferry Terminal", "The crew panel's first act is to remove the cup desk. Its second is to put it back, a little to the left, for night passes."},
            {"Amal", "Every employer signed. Farah gets a vote too. She's proposed that we run the launch on both holidays."},
            {"Layla", "And Salim?"},
            {"Amal", "He stands in line like the rest of us. Last night he let three people go ahead. Nearly missed his own boat."},
            {"Ferry Terminal", s.marks & HasRota
                ? "Safiya's volunteers set out their trial tap by the gangway. A single stand for now, until there's money for another."
                : "Huda carries her tools up the ramp. One last tap to mend, she says. This time Layla believes her."}
        }};
    case Taps:
        return {Cup, {
            {"Jasmine Garden", "The council officer hands three blue cords to the first keepers. Huda makes each of them take the lever apart and put it back together."},
            {"Safiya", "You could hear the vote all the way down at the clinic. Do you think Huda will let them get on with it?"},
            {"Layla", "She packed sandals. That's progress."},
            {"Safiya", s.marks & HasFare
                ? "Amal has the six-week guarantee. We can send one of our pairs down to the terminal for each late run."
                : "The launch only runs three nights a week. We're putting a stand on the long walk round for the other four."},
            {"Jasmine Garden", "On the new stand a small sign reads PLEASE TELL US IF THIS IS HARD TO USE. Someone has already moved the sign lower."}
        }};
    case Compact:
        return {Cup, {
            {"Fig Orchard", "The vote took three rounds. The first meeting takes longer. There are two ledgers on the table, one marked WATER, the other FARES."},
            {"Farah", "My sister says we've invented a third shift. She may have a point."},
            {"Safiya", "Then we'll alternate. One crew member and one keeper at every meeting. Each reads the other's book. New readers next month."},
            {"Layla", "And if one of you can't make it?"},
            {"Nora", "Someone comes for you. That's the entire point of a boat."},
            {"Fig Orchard", "Iman finally returns the casserole dish. It's full of rice with toasted almonds. The meeting breaks for lunch."}
        }};
    case Cup:
        return {File, {
            {"Sabil Fountain", "The repaired cistern has passed its test. Water runs down the stone for the first time in days. Huda works at a knot in the chain."},
            {"Huda", s.flags & SchoolTeam
                ? "That little fellow brought me a paper moon for the reopening. We found a place for it above the tap."
                : "The baker's runners made one last round. There's a loaf here for you. And a tailor wants to know how your buttons are holding up."},
            {"Layla", "I wanted to do something for her. Something she'd have liked."},
            {"Huda", "Bismillah."},
            {"Sabil Fountain", "Huda drinks, then fills the cup again and sets it in Layla's hands. The chain is exactly long enough."},
            {"Layla", "May Allah have mercy on her. She'd have liked that."}
        }};
    case File:
        return {Done, {
            {"Nabil", "Where shall I file the eighth slip? With the investigation or with today's round?"},
            {"Layla", "Today's round. It was a delivery."},
            {"Dispatch desk", "Layla slips a long red pencil into the visor for the next driver. In her pocket, seven short ones knock softly together."},
            {endings[outcome(s.flags)], "A Cup for the Road  /  End. Safira Dispatch is open for business. You can keep exploring the city and working the board."}
        }};
    default: return {Done, {}};
    }
}

Scene script(const Story& s) {
    if (s.stage < Deed) return cupAndChain(s);
    if (s.stage < Ticket) return twoLeads(s);
    if (s.stage < Board) return otherPassenger(s);
    if (s.stage < Hearing) return projects(s);
    return inTrust(s);
}

bool openPage(const Story& s, const Scene& scene) {
    return s.page >= 0 && static_cast<std::size_t>(s.page) < scene.lines.size();
}

void finishStop(Story& s, Player& player, int destination) {
    const Stop& stop = stops[s.stage];
    const auto pay = [](int& balance, int gain) {
        balance = std::min(balance, std::numeric_limits<int>::max() - gain) + gain;
    };
    pay(player.money, stop.pay);
    pay(player.reputation, stop.reputation);
    s.marks |= stop.evidence;
    s.stage = destination;
    s.page = 0;
    s.puzzle = 0;
    s.talking = false;
    if (destination == Done) s.ending = outcome(s.flags);
}

// A choice that skips a section must also skip its evidence. Reject damaged
// saves that could pay twice for a lead or unlock a vote without its plan.
bool validRoute(const Story& s) {
    const int at = s.stage;
    if (at < Returns || at > Done || s.flags < 0 || s.flags >= 2 * Joint) return false;
    int expected = 0;
    if (at >= Courtyard) expected |= Inspected;
    if (at >= Reconcile || (at >= LoadingBay && at <= Scales && !(s.flags & PortFirst))) expected |= HasDeed;
    if (at >= Reconcile || (at >= Deed && at <= Tea && (s.flags & PortFirst))) expected |= HasWeights;
    if (at >= Beacon) expected |= HasTicket;
    if (at >= Vote) expected |= Presented;
    const int completed = s.marks & (HasFare | HasRota);
    if (s.marks != (expected | completed)) return false;

    if (at < CountJars && (s.flags & Notice)) return false;
    if (at < Courtyard && (s.flags & CoSign)) return false;
    if (at <= Bread && (s.flags & SchoolTeam)) return false;
    if (at == School && !(s.flags & SchoolTeam)) return false;
    if (at < Deed && (s.flags & PortFirst)) return false;
    if (!(s.marks & HasWeights) && at != Scales && (s.flags & Delegate)) return false;
    if (at < Trustees && (s.flags & Statement)) return false;

    const bool tapsFirst = (s.flags & TapsFirst) != 0;
    if (at < Board && (completed || tapsFirst)) return false;
    if (at == Board && (tapsFirst ? completed != HasRota : (completed & HasRota) != 0)) return false;
    if (at >= NightSky && at <= LastBoat && completed != (tapsFirst ? HasRota : 0)) return false;
    if (at >= Reach && at <= Keepers && completed != (tapsFirst ? 0 : HasFare)) return false;
    if (at >= Hearing && tapsFirst && !(completed & HasRota)) return false;
    if (at >= Hearing && completed == HasRota && !tapsFirst) return false;
    if (at == Partners && completed != (HasFare | HasRota)) return false;

    const int plan = s.flags & (Auditor | Sailors | Neighbours | Joint);
    if (at < Audit) return !plan;
    if (!plan || (plan & (plan - 1))) return false;
    if (at <= Compact && plan != (Auditor << (at - Audit))) return false;
    if ((plan & (Sailors | Joint)) && !(completed & HasFare)) return false;
    if ((plan & (Neighbours | Joint)) && !(completed & HasRota)) return false;
    return true;
}
} // namespace

bool validStory(const Story& s) {
    if (!validRoute(s)) return false;
    if (s.stage == Done) {
        return !s.talking && s.ending == outcome(s.flags) && !s.page && !s.puzzle;
    }
    if (s.ending || s.puzzle < 0 || s.puzzle > 1) return false;
    const auto scene = script(s);
    if (!openPage(s, scene)) return false;
    if (!s.puzzle) return true;
    const auto& line = scene.lines[s.page];
    return line.first.to == tryAgain || line.second.to == tryAgain || line.third.to == tryAgain;
}

Target storyTarget(const Story& s, const City& city) {
    if (s.ending || s.stage < Returns || s.stage >= Done) return {};
    const auto& stop = stops[s.stage];
    const auto& place = city.at(stop.site);
    return {place.pos, stop.title, place.name + " / " + stop.task, true};
}

bool beginStory(Story& s, const City& city, const Player& player) {
    if (s.talking || s.ending || !validStory(s)) return false;
    const Vec pos = city.at(stops[s.stage].site).pos;
    if (!(distance(player.pos, pos) <= storyRadius)) return false;
    s.talking = true;
    return true;
}

Talk storyTalk(const Story& s) {
    if (!s.talking) return {};
    const auto scene = script(s);
    if (!openPage(s, scene)) return {};
    const auto& line = scene.lines[s.page];
    Talk talk{line.speaker, line.text, {}};
    for (const Reply reply : {line.first, line.second, line.third}) {
        if (reply.label) talk.choices.emplace_back(reply.label);
    }
    return talk;
}

void advanceStory(Story& s, Player& player, int choice) {
    if (!s.talking || choice < 0 || choice > 2) return;
    const auto scene = script(s);
    if (!openPage(s, scene)) return;
    const auto& line = scene.lines[s.page];
    const Reply replies[] = {line.first, line.second, line.third};
    const Reply reply = replies[choice];
    if (choice && !reply.label) return;
    if (reply.to == tryAgain) {
        s.puzzle = 1;
        return;
    }
    s.puzzle = 0;
    s.flags |= reply.decision;
    if (reply.to != nextLine) {
        finishStop(s, player, reply.to);
    } else if (static_cast<std::size_t>(++s.page) == scene.lines.size()) {
        finishStop(s, player, scene.exit);
    }
}

std::string storyChapter(const Story& s) {
    if (s.ending > 0 && s.ending <= 4) return endings[s.ending];
    if (s.stage < Deed) return chapters[0];
    if (s.stage < Ticket) return chapters[1];
    if (s.stage < Board) return chapters[2];
    if (s.stage < Hearing) return chapters[3];
    return chapters[4];
}

std::vector<std::string> storyJournal(const Story& s) {
    std::vector<std::string> notes;
    if (s.stage < Returns || s.stage > Done) return notes;
    const int at = s.stage;
    if (at > Returns) notes.emplace_back(s.flags & Notice
        ? "I warned the drivers. Seven new receipts carry Mama's name, two winters after her death."
        : "Nabil held back the receipts. Mama's name on seven new slips, two winters after her death.");
    if (s.marks & Inspected) notes.emplace_back(s.flags & CoSign
        ? "The eighth slip has my name and Huda's. Four jars at the sabil, eight short of the invoice."
        : "I signed the eighth slip alone. Four jars at the sabil, eight short of the invoice.");
    if (at > Courtyard) notes.emplace_back(s.flags & SchoolTeam
        ? "The waqf pays for the drinking water. Parents at Olive School are organizing a relief relay."
        : "The waqf pays for the drinking water. The bakers can take flasks to people who cannot queue.");
    if (at > Relay) notes.emplace_back("Seven days, eight jars away from the steps each day. Fifty-six to account for.");
    if (at > LightTable) notes.emplace_back("A printer copied the coffee splash along with Mama's signature on every slip.");
    if (at > Original) notes.emplace_back("Dispatch sent scans to Salim when the warehouse took over. I need both the deed and the port count.");
    const auto deed = "Zaynab allowed water on the road when the tank fails. Nobody should pay for a cup.";
    const auto cargo = s.flags & Delegate
        ? "Five jars reached the pier daily. The crew delegate will speak. The bridge report backs her up."
        : "Five jars reached the pier daily. I can prove it from public records without naming a worker.";
    if ((s.marks & HasDeed) && !(s.flags & PortFirst)) notes.emplace_back(deed);
    if (s.marks & HasWeights) notes.emplace_back(cargo);
    if ((s.marks & HasDeed) && (s.flags & PortFirst)) notes.emplace_back(deed);
    if (at > Reconcile) notes.emplace_back("Twenty-one jars went elsewhere. The truck stopped at the terminal before crossing the bridge.");
    if (s.marks & HasTicket) notes.emplace_back("Cup hire is compulsory. A little boat on the ticket and two holes in the edge.");
    if (at > Register) notes.emplace_back("Amal takes a launch out at 23.30. There is no late crossing on the timetable.");
    if (at > Reckoning) notes.emplace_back(s.flags & Statement
        ? "Salim copied the name and charged for cups to buy night crossings. I'll read his statement aloud."
        : "Salim copied the name and charged for cups to buy night crossings. He'll answer in person.");
    if (at > Trustees) notes.emplace_back("The cup fee is gone. The launch needs its own fares. The waqf is an amanah, a trust.");
    if (at >= Board && at < Hearing) notes.emplace_back("Before the hearing I can build one or both proposals. An open register is already on the agenda.");
    const auto fares = "Employers signed for six weeks of night fares. The crews can form a panel.";
    const auto keepers = "Safiya tested the low lever. The vendors signed a rota to keep the stands working.";
    if ((s.marks & HasFare) && !(s.flags & TapsFirst)) notes.emplace_back(fares);
    if (s.marks & HasRota) notes.emplace_back(keepers);
    if ((s.marks & HasFare) && (s.flags & TapsFirst)) notes.emplace_back(fares);
    if (s.marks & Presented) notes.emplace_back("The port contractor will cover refunds. All seven invoices will be corrected.");
    if (outcome(s.flags)) notes.push_back(std::string("Council vote / ") + endings[outcome(s.flags)]);
    if (at < Done) {
        const auto& stop = stops[at];
        notes.push_back(std::string(stop.title) + " / " + stop.task);
    } else {
        notes.emplace_back("I filed the eighth slip with the ordinary deliveries. There's a red pencil in the visor again.");
    }
    std::reverse(notes.begin(), notes.end());
    return notes;
}

} // namespace safira

