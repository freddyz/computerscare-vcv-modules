#include "PatchSaveNaming.hpp"
#include <cstdio>
#include <cstdlib>
#include <set>
using namespace computerscare::patch_saves;
void require(bool ok, const char* message) {
  if(!ok){std::fprintf(stderr,"%s\n",message);std::exit(1);}
}
int main() {
  Options opts;
  int checked = 0;
  for (const auto& sep : separators()) {
    opts.separator = sep;
    for (int width = 1; width <= 4; ++width) {
      opts.digits = width;
      for (int number : {0, 1, 8, 9, 10, 98, 99, 999, 9999}) {
        auto file = [&](int n) {
          auto digits = std::to_string(n);
          if (int(digits.size()) < width)
            digits.insert(0, width - digits.size(), '0');
          return "song" + sep + digits + ".vcv";
        };
        std::vector<std::string> siblings = {"song-other99.vcv", "song999.wav",
                                             "song2-fox8.vcv"};
        if (number) siblings.push_back(file(number));
        auto actual = nextFilename("song", siblings, opts);
        auto expected = file(number + 1);
        require(
            actual == expected,
            ("From song, expected " + expected + ", got " + actual).c_str());
        auto stem = actual.substr(0, actual.size() - 4);
        require(nextFilename(stem, {}, opts) == file(number + 2),
                ("Reopening " + actual + " lost number format").c_str());
        ++checked;
      }
    }
  }
  opts.separator = "-v";
  opts.digits = 3;
  require(nextFilename("Buchla281", {}, opts) == "Buchla281-v001.vcv",
          "Protect model numbers when a separator is selected");
  require(nextFilename("take_002",
                       {"TAKE_0010.VCV", "take_43.vcv", "take-v999.vcv"},
                       opts) == "take_0044.vcv",
          "Preserve existing separator and widest padding independently of "
          "largest number");
  require(nextFilename("take-v999-dub", {}, opts) == "take-v999-dub-v001.vcv",
          "First numbered branch honors preference");
  opts.custom = parseWords("Red\r\nblue red\tBLUE");
  opts.useCustom = true;
  require(opts.custom == std::vector<std::string>({"Red", "blue"}),
          "Keep first spelling and order across pasted whitespace");
  for (auto word : std::vector<std::string>{
           "", "  ", "../a", "a/b", "a-b", "a1", "a.b", std::string(49, 'a')}) {
    bool invalid = false;
    try {
      parseWords(word);
    } catch (const std::invalid_argument&) {
      invalid = true;
    }
    require(invalid, ("Unsafe custom word accepted: " + word).c_str());
    invalid = false;
    try {
      BranchCandidates("take", {}).named(word);
    } catch (const std::invalid_argument&) {
      invalid = true;
    }
    require(invalid, ("Unsafe branch accepted: " + word).c_str());
  }
  BranchCandidates custom("take2-Red", {"take2-BLUE.VCV"});
  require(custom.next(opts) == "take2-RedRed.vcv",
          "Occupied singles advance to a paired custom name");
  require(custom.named("solo") == "take2-solo.vcv",
          "Manual name can be outside the dictionary");
  opts.custom = {"owl"};
  require(BranchCandidates("song", {"song-owl.vcv", "song-owlowl.vcv"})
                  .next(opts) == "song-owlowlowl.vcv",
          "Single-word list still finds distinct branches");
  std::printf(
      "%d number-format cases plus branch validation and vocabulary exhaustion "
      "passed\n",
      checked);
  require(nextFilename("patchxyz",{})=="patchxyz1.vcv","Append a number to an unnumbered patch");
  require(nextFilename("test1",{})=="test2.vcv","Increment a trailing number without stripping the folder name");
  require(nextFilename("horse2-pig",{})=="horse2-pig1.vcv","Numbered saves retain the branch suffix");
  require(nextFilename("horse2-pig1",{})=="horse2-pig2.vcv","Increment the outermost trailing number only");
  require(nextFilename("horse2-pig",{"horse2-pig1.vcv","horse2-pig3.vcv","horse9.vcv","horse2-fox99.vcv"})=="horse2-pig4.vcv","Use highest sibling number plus one, not gaps or another branch");
  require(nextFilename("123",{})=="124.vcv","Entirely numeric filenames increment normally");
  require(nextFilename("take009",{})=="take010.vcv","Preserve leading-zero width");
  require(nextFilename("x99999999999999999999",{})=="x100000000000000000000.vcv","Large numeric suffixes cannot overflow");
  require(branchFilename("horse2-pig1",0)=="horse2-pig1-pig.vcv","Branches append to the full current name");
  const unsigned count=unsigned(words().size());
  std::set<std::string> names;
  for(unsigned i=0;i<count;++i){const char* word=words()[i];require(word&&std::string(word).size()<=6,"Branch words are present and short");names.insert(word);}
  require(names.size()==150,"Exactly 150 unique branch words");
  require(!names.count("coot") && !names.count("kite") && !names.count("skink"),"Excluded suffixes are not generated");
  require(branchBase("patch2-coot")=="patch2" && branchBase("patch2-skinkfox")=="patch2","Retired suffixes remain readable");
  require(branchFilename("horse",unsigned(words().size()))=="horse-pigpig.vcv","Exhausted word set concatenates words instead of numbers");
  require(branchBase("patch2-pig")=="patch2"&&branchBase("patch2-horseflax")=="patch2","Root branches recognize single and concatenated word suffixes");
  require(branchBase("patch2-pig1")=="patch2-pig1"&&branchBase("my-project")=="my-project","Numbered versions and unknown suffixes remain literal");
  require(branchFilename("patch2-pig",1)=="patch2-shrew.vcv","Root branch saves create siblings");
  require(branchBase("my-project009-Blue")=="my-project009","Custom suffix after numbered stem");
  for(const auto* literal:{"patch-fox","patch2-","patch2--","patch2-foo_bar","patch2-b2b","-fox"})
    require(branchBase(literal)==literal,"Keep standalone or malformed names intact");
  require(BranchCandidates("patch-fox",{},0).next()=="patch-fox-pig.vcv","Standalone hyphenated patch");
  require(BranchCandidates("patch-fox",{"patch.vcv"},0).next()=="patch-pig.vcv","Known parent creates a sibling");
  require(BranchCandidates("patch2-custom",{},0).next()=="patch2-pig.vcv","Custom branch creates a sibling");
  BranchCandidates outside("patch2-pig",{},0);require(outside.next()=="patch2-shrew.vcv","An outside root is not selected again inside its new folder");
  BranchCandidates folded("patch2",{"PATCH2-PIG.VCV"},0);require(folded.next()=="patch2-shrew.vcv","Filename index respects ASCII case conflicts");
  std::vector<std::string> occupied;
  for(unsigned i=0;i<count;++i)occupied.push_back(branchFilename("patch2",i));
  BranchCandidates allWords("patch2-pig",occupied,0);require(allWords.next()=="patch2-pigpig.vcv","All occupied single words select a two-word name");
  for(unsigned i=count;i<count+count*count;++i)occupied.push_back(branchFilename("patch2",i));
  require(!names.count("clam")&&names.count("horse")&&names.count("goat"),"Removed word is not generated and animal replacements are present");
  require(branchBase("patch2-clam")=="patch2","Old removed-word filenames still create siblings");
  BranchCandidates allPairs("patch2",occupied,0);require(allPairs.next()=="patch2-pigpigpig.vcv","Exhausted pairs select a three-word name without disk probes");
  std::set<std::string> branches;
  for(unsigned i=0;i<300;++i)branches.insert(branchFilename("horse",i,73));
  require(branches.size()==300,"Branch retries do not repeat filenames");
  std::puts("Patch save names, branch preservation, collisions, numeric suffixes and 150-word list passed");
}
