#pragma once
#include <stdint.h>

namespace mix {
// Each round starts with a free card. Only News enters the payment path.
enum Kind { History, News, Motivation, Poetry, Household, Block };
constexpr unsigned count=16;
// Preserve saved positions 0..79. Each round gets one extra block page
// at 80..95 so an upgrade cannot reinterpret a saved turn as news.
constexpr unsigned deckSteps=5*count;
constexpr unsigned cycle=deckSteps+count;
inline Kind kind(unsigned step) { return step>=deckSteps?Block:Kind(step%5); }
inline unsigned advance(unsigned step) {
  if (kind(step)==Household) return deckSteps+step/5;
  if (kind(step)==Block) return ((step-deckSteps+1)%count)*5;
  return step+1;
}
inline const char* title(Kind k) {
  static const char* names[]={"History","World Brief","A little motivation","Poetry","Around the house","Block Monitor"};
  return names[k];
}
// An odd stride visits every card in a power-of-two deck before repeating.
inline unsigned index(unsigned step, uint32_t seed) {
  unsigned deck=kind(step)==History?0:unsigned(kind(step))-1;
  unsigned bits=seed>>(7*deck);
  return ((bits&15)+(step/5)*(((bits>>4)&7)*2+1))%count;
}
struct Card { const char *first,*second,*by; };
inline Card card(unsigned step,uint32_t seed) {
  static const Card history[]={
    {"In 1969, two people walked on the Moon.","A third orbited it alone.","Apollo 11"},
    {"Oxford was teaching students by 1096,","centuries before the Aztec Empire.","England"},
    {"In 1840, the Penny Black became the first","adhesive postage stamp used by the public.","Great Britain"},
    {"The Eiffel Tower opened for the 1889","World's Fair in Paris.","France"},
    {"In 1893, New Zealand gave women the vote","in parliamentary elections.","New Zealand"},
    {"In 1925, a relay of dog teams carried","diphtheria serum to Nome.","Alaska"},
    {"In 1804, Haiti declared independence","after a revolution led by enslaved people.","Caribbean"},
    {"The first modern Olympic Games took place","in Athens in 1896.","Greece"},
    {"In 1867, four provinces joined together","to form the Dominion of Canada.","Confederation"},
    {"The first message sent over ARPANET","in 1969 was just two letters: LO.","California"},
    {"The Panama Canal opened in 1914,","linking the Atlantic and Pacific oceans.","Panama"},
    {"In 1453, Constantinople fell to the army","of the Ottoman sultan Mehmed II.","Byzantine Empire"},
    {"In 1989, the Berlin Wall opened","after dividing the city for 28 years.","Germany"},
    {"In 1911, Roald Amundsen and four others","reached the South Pole.","Antarctica"},
    {"In 1961, Yuri Gagarin became the first","person to orbit Earth.","Vostok 1"},
    {"In 1960, Brasilia replaced Rio de Janeiro","as the capital of Brazil.","Brazil"}
  };
  static const Card sayings[]={
    {"Make the first step small enough","to take before the kettle boils.",""},
    {"Give the next ten minutes","to the thing you keep putting off.",""},
    {"A rough draft gives tomorrow's self","something to improve.",""},
    {"When the plan feels too big,","choose one corner and start there.",""},
    {"Leave a little evidence today","of the person you want to become.",""},
    {"Ask the question you wish","somebody else would ask.",""},
    {"Try once more, this time","with what the last try taught you.",""},
    {"Give a good idea a place to land.","Write it down.",""},
    {"A short walk can give a stubborn problem","a different shape.",""},
    {"Tell someone exactly what they did well.","They might do it again.",""},
    {"Start with the tools in reach.","The first attempt will teach you what is missing.",""},
    {"A little curiosity can turn","a wrong turn into a discovery.",""},
    {"Give a difficult task","your best five minutes.",""},
    {"Take a moment to notice","what used to be hard.",""},
    {"Leave the next step in plain sight.","Make it easy to begin again.",""},
    {"Do one small favour today","that nobody asked for.",""}
  };
  static const Card poems[]={
    {"Shall I compare thee to a summer's day?","Thou art more lovely and more temperate:","William Shakespeare, Sonnet 18"},
    {"I wandered lonely as a cloud","That floats on high o'er vales and hills,","William Wordsworth, I Wandered Lonely as a Cloud"},
    {"Tyger Tyger, burning bright,","In the forests of the night;","William Blake, The Tyger"},
    {"Who has seen the wind?","Neither I nor you:","Christina Rossetti, Who Has Seen the Wind?"},
    {"How do I love thee? Let me count the ways.","","Elizabeth Barrett Browning, Sonnet 43"},
    {"A thing of beauty is a joy for ever:","","John Keats, Endymion"},
    {"The sea is calm tonight.","The tide is full, the moon lies fair","Matthew Arnold, Dover Beach"},
    {"My heart leaps up when I behold","A rainbow in the sky:","William Wordsworth, My Heart Leaps Up"},
    {"Water, water, every where,","Nor any drop to drink.","Samuel Taylor Coleridge, The Rime of the Ancient Mariner"},
    {"If Winter comes, can Spring be far behind?","","Percy Bysshe Shelley, Ode to the West Wind"},
    {"I will arise and go now, and go to Innisfree,","","W. B. Yeats, The Lake Isle of Innisfree"},
    {"Once upon a midnight dreary,","while I pondered, weak and weary,","Edgar Allan Poe, The Raven"},
    {"There is no Frigate like a Book","To take us Lands away","Emily Dickinson, There is no Frigate like a Book"},
    {"I celebrate myself, and sing myself,","","Walt Whitman, Song of Myself"},
    {"To strive, to seek, to find, and not to yield.","","Alfred, Lord Tennyson, Ulysses"},
    {"The year's at the spring,","And day's at the morn;","Robert Browning, Pippa Passes"}
  };
  static const Card tips[]={
    {"Store each set of sheets inside","one of its matching pillowcases.",""},
    {"Label both ends of each cable","before you unplug your desk.",""},
    {"Keep a pencil beside the freezer","and date each container as it goes in.",""},
    {"Photograph the back of your TV","before disconnecting the cables.",""},
    {"Put a folded towel under a vase","while rearranging flowers on a table.",""},
    {"Mark a repeat purchase on the shopping list","when you open the last spare.",""},
    {"Roll a lemon under your palm","before squeezing it for juice.",""},
    {"Keep spare buttons in a labelled envelope","with a photo of the garment.",""},
    {"Use a lint roller to lift pet hair","from fabric lampshades.",""},
    {"Hang a small bag by the door","for things that need to be returned.",""},
    {"Tuck a note with the paint colour","inside a cupboard in each room.",""},
    {"Fold shirts upright in a drawer","so you can see every colour at once.",""},
    {"Keep a tape measure by the front door","for checking furniture dimensions.",""},
    {"Put small socks in a mesh laundry bag","to keep pairs together in the wash.",""},
    {"Keep a list of freezer contents on the door.","Cross things off as you use them.",""},
    {"Use an ice cube tray to freeze leftover stock","in small portions for sauces.",""}
  };
  static_assert(sizeof(history)/sizeof(Card)==count && sizeof(sayings)/sizeof(Card)==count &&
                sizeof(poems)/sizeof(Card)==count && sizeof(tips)/sizeof(Card)==count,"deck size");
  unsigned i=index(step,seed);
  switch(kind(step)) {
    case History:return history[i];
    case Motivation:return sayings[i];
    case Poetry:return poems[i];
    case Household:return tips[i];
    default:return {"","",""};
  }
}
}
