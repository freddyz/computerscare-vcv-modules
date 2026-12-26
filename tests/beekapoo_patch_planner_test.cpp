#include "Beekapoo/generation/BeekapooPatchPlanner.hpp"
#include "Beekapoo/editing/BeekapooMemberLayout.hpp"
#include "Beekapoo/panel/BeekapooLabels.hpp"
#include "Beekapoo/patch/BeekapooExposurePlan.hpp"
#include "Beekapoo/panel/BeekapooParamLayout.hpp"
#include "Beekapoo/panel/BeekapooPortLayout.hpp"
#include "Beekapoo/panel/BeekapooCompactLayout.hpp"
#include <cassert>
#include <iostream>
#include <set>
using namespace beekapoo_patch;
#include "BeekapooDefinitionFixture.inc"
const std::vector<Spec>& library() {
  static const auto specs = [] {
    std::vector<Spec> result;
    for (auto slug : {"VCO","LFO","Noise","VCF","VCA-1","Delay","ADSR","VCMixer"})
      result.push_back(portLibrary().at({"Fundamental",slug}));
    return result;
  }(); return specs;
}
struct TestPlanner : beekapoo_patch::Planner {
  explicit TestPlanner(uint32_t seed) : beekapoo_patch::Planner(seed,library()) {}
  TestPlanner(uint32_t seed, const std::vector<Spec>& specs) : beekapoo_patch::Planner(seed,specs) {}
};
void testGenerationPreferences() {
  auto cyclic=[](const Plan& p) {
    std::vector<std::set<int>> reachable(p.modules.size());
    for(auto c:p.cables)reachable[c.from.node].insert(c.to.node);
    for(size_t pass=0;pass<p.modules.size();++pass)
      for(auto c:p.cables)reachable[c.from.node].insert(reachable[c.to.node].begin(),reachable[c.to.node].end());
    for(size_t i=0;i<reachable.size();++i)if(reachable[i].count(int(i)))return true;
    return false;
  };
  Spec source{"untyped source", {{0,{}, {},0},{1,{}, {},0}},
              {{0,{},0,{},0,1},{1,{},0,{},1,1}}, {}, {}, {{0},{1}}};
  ExposureCounts one{0,1,0};
  for(unsigned seed=0;seed<100;++seed) {
    std::vector<Spec> specs{source};auto p=Planner(seed,specs).make(3,&one);
    assert(p.modules.size()==3&&!cyclic(p));
    assert(p.outputs.size()==1&&p.outputs[0].port==1);
  }
  auto feedback=source;
  for(auto& in:feedback.modulationInputs)in.feedbackWeight=10;
  int loops=0;
  for(unsigned seed=0;seed<100;++seed) {
    std::vector<Spec> specs{feedback};Planner planner(seed,specs);auto p=planner.make(3,&one);
    assert(planner.validate(p).empty());loops+=cyclic(p);
    assert(p.outputs[0].port==1);
  }
  assert(loops>40);
  source.outputs[1].exposeWeight=0;
  std::vector<Spec> excluded{source};
  assert(Planner(1,excluded).make(3).modules.empty());
  // No model names or signal types are needed to insert a dependent modulator.
  source.outputs[1].exposeWeight=1;
  Spec dependent{"dependent", {{1,{}, {},0}}, {{0,{{{0}}},0,{},0,20}}, {}, {}, {{0},{1}}};
  Spec processor{"processor", {{1,{}, {},0}}, {{0,{{{0}}},0,{},5,1}}, {}, {}, {{0},{1}}};
  std::vector<Spec> specs{source,dependent,processor};int returns=0;
  for(unsigned seed=0;seed<200;++seed) {
    Planner planner(seed,specs);auto p=planner.make(5,&one);assert(planner.validate(p).empty());
    for(auto e:p.outputs)assert(p.modules[e.node]!=1);
    for(auto c:p.cables)if(p.modules[c.from.node]==1) {
      bool driven=false;for(auto d:p.cables)driven|=d.to==Endpoint{c.from.node,0};assert(driven);
      returns+=c.to.port==1;
    }
    // Same seed and recipes reproduce the plan.
    auto again=Planner(seed,specs).make(5,&one);
    assert(again.modules==p.modules&&again.outputs==p.outputs&&again.cables.size()==p.cables.size());
    for(size_t i=0;i<p.cables.size();++i)assert(p.cables[i].from==again.cables[i].from&&p.cables[i].to==again.cables[i].to);
  }
  assert(returns>40);
}
void testBalancedParameterSelection() {
  std::vector<Endpoint> pool;
  for (int i = 0; i < 100; ++i) pool.push_back({0, i});
  for (int i = 0; i < 4; ++i) pool.push_back({1, i});
  auto key = [](Endpoint p) { return int64_t(p.node); };
  std::mt19937 rng(726);
  int large = 0, crowded = 0;
  std::vector<int> small(4);
  for (int trial = 0; trial < 12000; ++trial) {
    auto choice = beekapoo_selection::parameters(pool, 1, {}, key, rng).front();
    if (choice.node == 0) ++large; else ++small[choice.port];
    choice = beekapoo_selection::parameters(pool, 1, {{0, 8}}, key, rng).front();
    if (choice.node == 0) ++crowded;
  }
  // 100 candidates versus 4 has weights 4:2, not 100:4.
  assert(large > 7600 && large < 8400);
  for (int count : small) assert(count > 850 && count < 1150);
  assert(crowded > 1900 && crowded < 2500);
  std::mt19937 first(91), second(91);
  auto batch = beekapoo_selection::parameters(pool, 12, {}, key, first);
  assert(batch == beekapoo_selection::parameters(pool, 12, {}, key, second));
  std::set<std::pair<int,int>> unique;
  for (auto e : batch) unique.insert({e.node, e.port});
  assert(batch.size() == 12 && unique.size() == 12);
  auto all = beekapoo_selection::parameters(pool, 200, {}, key, first);
  unique.clear(); for (auto e : all) unique.insert({e.node, e.port});
  assert(all.size() == pool.size() && unique.size() == pool.size());
  assert(beekapoo_selection::parameters(std::vector<Endpoint>{}, 10, {}, key, first).empty());
  assert(beekapoo_selection::parameters(pool, 0, {}, key, first).empty());
  std::vector<Endpoint> equal;
  for (int node = 0; node < 4; ++node) for (int i = 0; i < 100; ++i) equal.push_back({node, i});
  int maximum = 0;
  for (int trial = 0; trial < 1000; ++trial) {
    int counts[4] = {};
    for (auto e : beekapoo_selection::parameters(equal, 12, {}, key, rng)) ++counts[e.node];
    maximum += *std::max_element(counts, counts + 4);
  }
  assert(maximum < 4600); // Repeated picks reduce each chosen module's weight.
  std::cout << "Balanced parameter selection: capped size weights, existing exposure, diversity, uniqueness and seeded repeatability passed\n";
}
int main() {
  testBalancedParameterSelection();
  testGenerationPreferences();
  {
    auto logic=portLibrary().at({"Fundamental","Logic"});
    Spec source{"Source",{},{{0,{}},{1,{}}}};
    std::vector<Spec> specs{source,logic};
    Plan p;p.modules={0,1};p.outputs={{1,2}};
    p.cables={{{0,0},{1,0}},{{0,0},{1,1}}};
    auto original=p;
    TestPlanner planner(42,specs);
    planner.diversifyInputSources(p);
    assert(planner.validate(p).empty());
    assert((p.cables[0].from==Endpoint{0,0}));
    assert((p.cables[1].from==Endpoint{0,1})); // Different jacks on one module count.
    assert(p.outputs==original.outputs&&p.inputs==original.inputs&&p.parameters==original.parameters);
    specs[0].outputs.pop_back();
    TestPlanner limited(42,specs);p=original;
    limited.diversifyInputSources(p);
    assert(limited.validate(p).empty()&&p.cables[0].from==p.cables[1].from);
    // An alternative whose prerequisite isn't connected must not be used.
    specs[0].inputRules={{0}};
    specs[0].outputs.push_back({1,{{{0}}}});
    TestPlanner conditional(42,specs);p=original;
    conditional.diversifyInputSources(p);
    assert(conditional.validate(p).empty()&&p.cables[0].from==p.cables[1].from);
  }
  {
    std::vector<Spec> specs{portLibrary().at({"Fundamental","VCMixer"})};
    for(unsigned seed=0;seed<1000;++seed) {
      TestPlanner planner(seed,specs);auto p=planner.make(4);
      assert(p.modules.size()==4&&planner.validate(p).empty());
      for(int node=0;node<4;++node) {
        std::map<int,Endpoint> inputs;
        for(auto c:p.cables)if(c.to.node==node)inputs[c.to.port]=c.from;
        assert(inputs.count(1)&&inputs.count(2));
        assert(!(inputs[1]==inputs[2]));
      }
    }
  }
  {
    // No source and no spare jacks: all four modules must form a real loop.
    const std::vector<Spec> choices{{"Processor", {{0}}, {{0, {{{0}}}}}, {{0}}, {}, {{0}}}};
    for(unsigned seed=0;seed<1000;++seed) {
      TestPlanner planner(seed,choices);
      auto p=planner.make(4);
      assert(p.modules.size()==4 && p.cables.size()==4 && p.inputs.empty());
      assert(!p.outputs.empty() && planner.validate(p).empty());
      for(int i=0;i<4;++i) {
        bool found=false;
        for(auto c:p.cables)found|=c.from==Endpoint{(i+3)%4,0}&&c.to==Endpoint{i,0};
        assert(found);
      }
      auto broken=p;broken.cables.pop_back();
      assert(!planner.validate(broken).empty());
    }
    ExposureCounts exact{0,1,4};
    assert(TestPlanner(1,choices).make(4,&exact).modules.size()==4);
    exact.inputs=1;
    assert(TestPlanner(1,choices).make(4,&exact).modules.empty());
  }
  {
    const std::vector<Spec> processors{
      portLibrary().at({"Fundamental","VCF"}),
      portLibrary().at({"Fundamental","Delay"}),
      portLibrary().at({"Fundamental","Process"}),
      portLibrary().at({"Fundamental","Logic"}),
      portLibrary().at({"Fundamental","Compare"})};
    std::set<int> seen;
    for(unsigned seed=0;seed<1000;++seed) {
      TestPlanner planner(seed,processors);
      auto p=planner.make(4);
      assert(p.modules.size()==4 && planner.validate(p).empty());
      seen.insert(p.modules.begin(),p.modules.end());
      for(int node=0;node<4;++node) {
        bool in=false,out=false;
        for(auto c:p.cables){in|=c.to.node==node;out|=c.from.node==node;}
        assert(in&&out);
        if(p.modules[node]>=3) {
          std::vector<Endpoint> sources;
          for(auto c:p.cables)if(c.to.node==node)sources.push_back(c.from);
          assert(sources.size()==2&&!(sources[0]==sources[1]));
        }
      }
    }
    assert(seen.size()==processors.size());
    for(const char* slug:{"Logic","Compare"}) {
      const std::vector<Spec> choices{portLibrary().at({"Fundamental",slug})};
      TestPlanner planner(0,choices);
      for(const auto& out:choices[0].outputs) {
        assert(out.requirements.size()==2);
        assert(out.requirements[0].anyOf==std::vector<int>{0});
        assert(out.requirements[1].anyOf==std::vector<int>{1});
        Plan p;p.modules={0,0};p.outputs={{0,out.port}};
        p.cables={{{0,out.port},{1,0}},{{0,out.port},{1,1}},
                  {{1,out.port},{0,0}},{{1,out.port},{0,1}}};
        assert(planner.validate(p).empty());
        for(size_t i=0;i<p.cables.size();++i) {
          auto broken=p;broken.cables.erase(broken.cables.begin()+i);
          assert(!planner.validate(broken).empty());
        }
      }
      auto p=planner.make(4);
      assert(p.modules.size()==4&&p.inputs.empty()&&planner.validate(p).empty());
    }
  }
  {
    const auto& process = portLibrary().at({"Fundamental", "Process"});
    const std::vector<Spec> choices{library()[0], library()[3], process};
    bool seen = false;
    for (unsigned seed = 0; seed < 100; ++seed) {
      TestPlanner planner(seed, choices);
      auto graph = planner.make(4);
      assert(!graph.modules.empty() && planner.validate(graph).empty());
      for (size_t node = 0; node < graph.modules.size(); ++node) {
        if (graph.modules[node] != 2) continue;
        seen = true;
        bool inputConnected = false;
        for (const auto& cable : graph.cables)
          inputConnected |= cable.to.node == int(node) && cable.to.port == 1;
        assert(inputConnected);
      }
    }
    assert(seen);
  }
  {
    // Every shipped definition can participate alongside ordinary sources.
    // This also exercises channel matching on processors outside Default.
    for (const auto& entry : portLibrary()) {
      std::vector<Spec> choices{library()[0], library()[3], entry.second};
      bool seen=false;
      for (unsigned seed=0; seed<120; ++seed) {
        TestPlanner planner(seed,choices);
        auto graph=planner.make(4);
        assert(!graph.modules.empty() && planner.validate(graph).empty());
        seen |= std::find(graph.modules.begin(),graph.modules.end(),2)!=graph.modules.end();
        for (auto e : graph.parameters) if (choices[graph.modules[e.node]].slug=="Pulses") {
          bool rowUsed=false;
          for (auto o : graph.outputs) rowUsed |= o.node==e.node && (o.port==e.port || o.port==e.port+10);
          for (auto c : graph.cables) rowUsed |= c.from.node==e.node && (c.from.port==e.port || c.from.port==e.port+10);
          assert(rowUsed);
        }
      }
      assert(seen);
    }
    auto& vco=portLibrary().at({"Fundamental","VCO"});
    for (const auto& r : vco.initial) if(r.param==4 || r.param==6)
      for(int i=0;i<=1000;++i) assert(std::abs(r.sample(i/1000.f))>=.59999f);
  }

  {
    // JSON port candidates must reach the planner without another allowlist.
    auto groups = [](const std::vector<Requirement>& values) {
      std::vector<std::vector<int>> result;
      for (const auto& value : values) result.push_back(value.anyOf);
      return result;
    };
    for (const auto& spec : library()) {
      const auto& rules = portLibrary().at({"Fundamental", spec.slug});
      assert(spec.modulationInputs.size() == rules.modulationInputs.size());
      for (size_t i = 0; i < rules.modulationInputs.size(); ++i) {
        const auto& actual = spec.modulationInputs[i];
        const auto& expected = rules.modulationInputs[i];
        assert(actual.id == expected.id);
        assert(groups(actual.prerequisites) == groups(expected.prerequisites));
        assert(groups(actual.affectedOutputs) == groups(expected.affectedOutputs));
      }
    }
  }
  {
    // Required groups are AND; alternatives are OR. Resolve input-to-input
    // dependencies, without requiring a special signal type at the source.
    Spec source{"source", {}, {{0, {}}}, {}, {}, {}};
    Spec processor{"processor", {}, {{0, {{{0}}, {{1,2}}}}}, {}, {},
                   {{0}, {1, {{{3}}}}, {2, {{{3}}}}, {3}}};
    std::vector<int> needed;
    assert(requiredInputs(processor, processor.outputs[0], [](int){return 0;}, needed));
    assert((needed==std::vector<int>{0,3,1}));
    std::vector<Spec> specs{source,processor};
    TestPlanner test(1,specs);
    Plan graph;graph.modules={0,1};graph.outputs={{1,0}};
    graph.cables={{{0,0},{1,0}},{{0,0},{1,1}},{{0,0},{1,3}}};
    assert(test.validate(graph).empty());
    graph.cables.pop_back();assert(!test.validate(graph).empty());
    graph.cables={{{0,0},{1,0}},{{0,0},{1,2}},{{0,0},{1,3}}};
    assert(test.validate(graph).empty());
    graph.cables.erase(graph.cables.begin());assert(!test.validate(graph).empty());
    // Any ordinary oscillator output is now allowed to drive an envelope.
    std::vector<Spec> untyped{library()[0],library()[6]};
    Plan envelope;envelope.modules={0,1};envelope.outputs={{1,0}};
    envelope.cables={{{0,0},{1,4}}};
    assert(TestPlanner(1,untyped).validate(envelope).empty());
    // Omitted Delay CV prerequisites inherit the selected output's input rule.
    const auto& delay=library()[5];
    assert(!portUseful(delay,delay.modulationInputs[0],[](int){return false;},[](int i){return i==0;}));
    assert(portUseful(delay,delay.modulationInputs[0],[](int i){return i==4;},[](int i){return i==0;}));
    // Separate AND groups for used outputs also work for controls.
    Control control{0, {}, {{{0,1}},{{2,3}}}};
    assert(!controlUseful(control,[](int){return true;},[](int i){return i==0;}));
    assert(controlUseful(control,[](int){return true;},[](int i){return i==0||i==3;}));
    // Equal preference allows either main output; never the lower-priority tap.
    Spec preferred{"preferred", {}, {{0, {},1},{1,{},1},{2,{}}}, {}, {}, {}};
    std::vector<Spec> choices{preferred, library()[3]};
    std::set<int> selected;
    for(unsigned seed=0;seed<100;++seed) {
      auto plan=TestPlanner(seed,choices).make(3);
      for(auto cable:plan.cables)if(plan.modules[cable.from.node]==0) {
        assert(cable.from.port!=2);selected.insert(cable.from.port);
      }
    }
    assert(selected.size()==2);
  }
  {
    // At 4 HP, three inputs and one output no longer reserve three rows of
    // extra control rows. Compression sacrifices captions before jacks.
    auto small=beekapoo::compactPanelLayout(60,200,5,3,1);
    assert(small.fits && small.portHeight+small.parameterMinimum+16<=200);
    assert(small.inputColumns==2 && small.outputColumns==1);
    auto dense=beekapoo::compactPanelLayout(45,180,3,1,1);
    assert(dense.fits);
    for(int params:{0,3,5,10,24,64})for(int ins:{0,1,3,8,24})for(int outs:{0,1,4,12}) {
      bool fitted=false;
      for(float width=45;width<=900;width+=15) {
        auto plan=beekapoo::compactPanelLayout(width,180,params,ins,outs);
        if(!plan.fits)continue;
        assert(plan.inputColumns>=1 && plan.outputColumns>=1);
        assert(plan.portHeight>=0 && plan.parameterMinimum>=0);
        assert(plan.portHeight+plan.parameterMinimum+16<=180.01f);
        assert(!ins || plan.inputWidth>=16);
        assert(!outs || plan.outputWidth>=16);
        fitted=true;break;
      }
      assert(fitted);
    }
    auto tightPort=beekapoo::planPortCell(22,30,true);
    assert(tightPort.label.h==8 && tightPort.jack.h==16);
    auto barePort=beekapoo::planPortCell(20,20,true);
    assert(barePort.label.h==0 && barePort.jack.h==16);
  }
  {
    std::vector<Spec> sourcesOnly{library()[0], library()[1]};
    std::vector<Spec> empty;
    assert(TestPlanner(1, empty).make().modules.empty());
    for(unsigned seed=0;seed<50;++seed) {
      TestPlanner planner(seed,sourcesOnly);
      auto p=planner.make(4);
      assert(p.modules.size()==4 && planner.validate(p).empty());
      for(int type:p.modules) assert(type==0 || type==1);
    }
  }

  {
    // Shuffled members, two rows, different widths, and an intentional gap.
    std::vector<beekapoo::MemberCell> cells{
        {7, 30, 8}, {10, 1, 5}, {4, 1, 6}, {20, 1, 2}, {2, 30, 5}};
    assert((beekapoo::hiddenMemberColumns(cells) == std::vector<int>{6, 1, 0, 3, 5}));
    auto next = beekapoo::nextMemberCell(cells);
    assert(next.x == 16 && next.row == 30);
    for (auto& cell : cells) {
      cell.x += 100;
      cell.row -= 140;
    }
    assert((beekapoo::hiddenMemberColumns(cells) == std::vector<int>{6, 1, 0, 3, 5}));
    next = beekapoo::nextMemberCell(cells);
    assert(next.x == 116 && next.row == -110);
    // Removing a middle panel leaves a gap instead of joining the survivors.
    cells.erase(cells.begin() + 1);
    assert((beekapoo::hiddenMemberColumns(cells) == std::vector<int>{5, 0, 2, 4}));
    assert(beekapoo::hiddenMemberColumns({}).empty());
  }

  {
    // A sparse output beside two input columns must get useful space and a
    // caption, not an anonymous miniature jack at the top of an empty box.
    auto panes=beekapoo::portPaneSpace(74,2,1,1);
    assert(panes.first>=40&&panes.second>=34&&panes.first+panes.second==74);
    auto out=beekapoo::planPortCell(panes.second+5,96,false);
    assert(out.large&&out.jack.w==27&&out.label.h>=10);
    auto large=beekapoo::planPortCell(90,110,false);
    assert(large.jack.w==27&&large.jack.h==29&&large.fontSize>out.fontSize-1);
    auto overlap=[](beekapoo::PortRect a,beekapoo::PortRect b) {
      return a.w>0&&b.w>0&&a.x<b.x+b.w-.01f&&b.x<a.x+a.w-.01f&&a.y<b.y+b.h-.01f&&b.y<a.y+a.h-.01f;
    };
    for(float width:{24.f,30.f,42.f,60.f,100.f})for(float height:{45.f,65.f,100.f,160.f})for(bool input:{false,true}) {
      auto cell=beekapoo::planPortCell(width,height,input);
      for(auto r:{cell.jack,cell.label})if(r.w>0) {
        assert(r.x>=-.01f&&r.y>=-.01f&&r.x+r.w<=width+.01f&&r.y+r.h<=height+.01f);
      }
      assert(!overlap(cell.jack,cell.label));
    }
  }
  {
    // Reading order follows the displayed module/channel namespace, including
    // matrix coordinates and double-digit channels, regardless of exposure order.
    std::vector<beekapoo::ParamLayoutItem> items{
        {"Input 10 output 2", 1}, {"Input 2 output 10", 0},
        {"Input 2 output 2", 0}, {"Input 2 output 1", 1},
        {"Input 10 output 1", 0}, {"Input 1 output 1", 0}};
    const std::vector<int> expected{5, 2, 1, 4, 3, 0};
    auto groups = beekapoo::paramGroups(items, false);
    assert(groups.size() == 1 && groups.front() == expected);
    for (float width : {60.f, 150.f, 300.f, 500.f})
      for (float height : {100.f, 240.f, 400.f})
        for (int method = 0; method < 3; ++method) {
          auto cells = method == 0 ? beekapoo::layoutParams(items, width, height, false)
                     : method == 1 ? beekapoo::rowParams(items, width, height, false)
                                   : beekapoo::compactParams(items, width, height, false);
          assert(cells.size() == expected.size());
          std::sort(cells.begin(), cells.end(), [](const beekapoo::ParamCell& a,
                                                 const beekapoo::ParamCell& b) {
            return a.y != b.y ? a.y < b.y : a.x < b.x;
          });
          for (size_t i = 0; i < cells.size(); ++i) assert(cells[i].index == expected[i]);
        }
    std::vector<beekapoo::ParamLayoutItem> source{
        {"Z 10",0},{"Attack",0},{"Z 2",0},{"Z 1",0},{"Bias",0}};
    auto keys = beekapoo::paramCaptionKeys(source, true);
    assert(keys[0] != keys[2] && keys[2] == keys[3]);
    for (float width : {45.f, 120.f, 400.f}) {
      auto cells = beekapoo::layoutParams(source, width, 175, true);
      assert(cells.size() == source.size());
      for (size_t i = 0; i < cells.size(); ++i) {
        assert(cells[i].index == int(i));
        if (i) assert(cells[i].y > cells[i-1].y ||
                      (cells[i].y == cells[i-1].y && cells[i].x > cells[i-1].x));
      }
    }
    std::vector<beekapoo::ParamLayoutItem> ties{
        {"Channel 02", 0}, {"Channel 2", 0}, {"Channel 10", 0}};
    assert((beekapoo::paramGroups(ties, false).front() == std::vector<int>{0, 1, 2}));
    std::vector<beekapoo::ParamLayoutItem> unnamed{{"Release", 1}, {"Release", 0}};
    assert((beekapoo::paramGroups(unnamed, false).front() == std::vector<int>{1, 0}));
  }
  {
    std::vector<beekapoo::ParamLayoutItem> labels{{"Frequency",0},{"Pulse width",0},{"Mix",1},{"Time",1},{"Feedback",1},{"Resonance",2},{"Cutoff",2},{"Drive",2}};
    // These dense arrangements previously discarded every caption. Smaller
    // whole-word captions must fit without shrinking the main controls.
    for(int count:{5,8}) {
      auto subset=labels;subset.erase(subset.begin()+count,subset.end());
      auto cells=beekapoo::layoutParams(subset,count==5?95:125,170,false);
      assert(cells.size()==subset.size());
      for(const auto& c:cells) {
        assert(c.labelWidth>0&&c.labelHeight>=10);
        assert(c.diameter>=32);
        float bottom=c.block>=0?c.captionY+c.labelHeight:c.y+c.diameter*.5f+5+c.labelHeight;
        assert(bottom<=170.01f);
      }
    }
    labels.erase(labels.begin()+5,labels.end());
    for (const auto& c : beekapoo::compactParams(labels, 165, 108, true)) {
      float gap = c.captionY - (c.y + c.diameter * .5f);
      assert(c.fixedCaption && gap >= 0 && gap <= 3.01f);
    }
    auto dense=beekapoo::compactParams(labels,95,142,false);
    assert(dense.size()==5);
    for(const auto& c:dense) {
      assert(c.diameter>=28&&c.labelWidth>0&&c.labelHeight>=24);
      assert(c.y-c.diameter*.5f>=0);
      assert(c.y+c.diameter*.5f+5+c.labelHeight<=142);
    }
  }
  {
    // Families occupy disjoint regions, with one caption and independently
    // sized knobs. Check every visible hitbox/caption, not global grid rows.
    using beekapoo::ParamLayoutItem;
    auto overlap=[](float x,float y,float w,float h,float xx,float yy,float ww,float hh) {
      return x<xx+ww-.02f&&xx<x+w-.02f&&y<yy+hh-.02f&&yy<y+h-.02f;
    };
    for(float width:{35.f,65.f,95.f,155.f,215.f,320.f})
      for(float height:{40.f,100.f,170.f,240.f})for(int count:{1,3,5,8,16,32,64,128})for(bool byModule:{false,true}) {
        std::vector<ParamLayoutItem> items;
        for(int i=0;i<count;++i)items.emplace_back(i%3==0?"Frequency":"Channel "+std::to_string(i)+" CV",i/4);
        auto cells=beekapoo::layoutParams(items,width,height,byModule);
        auto again=beekapoo::layoutParams(items,width,height,byModule);
        assert(cells.size()==items.size()&&again.size()==cells.size());
        std::set<int> indices;
        for(size_t i=0;i<cells.size();++i) {
          const auto& c=cells[i];
          assert(indices.insert(c.index).second);
          assert(c.diameter>0&&c.diameter<=64);
          assert(c.x-c.diameter*.5f>=-.01f&&c.x+c.diameter*.5f<=width+.01f);
          assert(c.y-c.diameter*.5f>=-.01f&&c.y+c.diameter*.5f<=height+.01f);
          assert(c.x==again[i].x&&c.y==again[i].y&&c.diameter==again[i].diameter);
          for(const auto& b:cells)if(c.index!=b.index)
            assert(!overlap(c.x-c.diameter*.5f,c.y-c.diameter*.5f,c.diameter,c.diameter,b.x-b.diameter*.5f,b.y-b.diameter*.5f,b.diameter,b.diameter));
          if(c.block<0||c.labelWidth<=0)continue;
          float left=c.captionX-c.labelWidth*.5f;
          assert(left>=-.01f&&left+c.labelWidth<=width+.01f);
          assert(c.captionY>=0&&c.captionY+c.labelHeight<=height+.01f);
          for(const auto& b:cells) {
            assert(!overlap(left,c.captionY,c.labelWidth,c.labelHeight,b.x-b.diameter*.5f,b.y-b.diameter*.5f,b.diameter,b.diameter));
            if(c.index!=b.index&&b.labelWidth>0)
              assert(!overlap(left,c.captionY,c.labelWidth,c.labelHeight,b.captionX-b.labelWidth*.5f,b.captionY,b.labelWidth,b.labelHeight));
          }
        }
      }
    std::vector<ParamLayoutItem> items{{"Frequency",0},{"Frequency",1},{"Frequency",2},{"Mix",3},{"Time",3}};
    auto cells=beekapoo::layoutParams(items,155,190,false);
    int shared=0;float smallest=64,largest=0;std::set<float> familyRows;
    for(const auto& c:cells){if(c.index<3){familyRows.insert(c.y);shared+=c.labelWidth>0;}smallest=std::min(smallest,c.diameter);largest=std::max(largest,c.diameter);}
    assert(shared==1&&familyRows.size()>1&&largest-smallest>2&&smallest>=40);
    std::vector<ParamLayoutItem> sparse{{"Frequency modulation",0},{"Pulse width modulation",0},{"Cutoff frequency",1},{"Resonance",1}};
    for(float height:{140.f,170.f,200.f}) {
      auto fitted=beekapoo::layoutParams(sparse,95,height,false);
      assert(fitted.size()==sparse.size());
      for(const auto& c:fitted)assert(c.diameter>=30);
    }
  }
  for(unsigned seed=0;seed<1000;++seed) {
    std::mt19937 rng(seed);
    auto empty=beekapoo::defaultExposureCounts(0,rng);
    assert(empty.inputs==0&&empty.parameters==0&&empty.outputs==0);
    for(int n=1;n<=100;++n) {
      auto c=beekapoo::defaultExposureCounts(n,rng);
      assert(c.inputs>=1&&c.inputs<=3);
      assert(c.parameters>=3&&c.parameters<=std::min(16,3+n));
      assert(c.outputs>=1&&c.outputs<=3);
    }
  }
  assert(beekapoo::abbreviatedLabel("Cutoff frequency")=="Cutoff Freq");
  assert(beekapoo::abbreviatedLabel("Pulse width")=="PW");
  assert(beekapoo::abbreviatedLabel("Pulse width modulation")=="PWM");
  assert(beekapoo::abbreviatedLabel("Channel 3 frequency")=="Ch3 Freq");
  assert(beekapoo::abbreviatedLabel("High pass filter")=="HP");
  assert(beekapoo::abbreviatedLabel("Highpass filter")=="HP");
  assert(beekapoo::abbreviatedLabel("Lowpass filter")=="LP");
  assert(beekapoo::abbreviatedLabel("Frequency modulation")=="FM");
  assert(beekapoo::abbreviatedLabel("Channel 2 frequency modulation")=="Ch2 FM");
  assert(beekapoo::abbreviatedLabel("Resonance")=="Res");
  assert(beekapoo::labelCase("Cutoff Freq", 0)=="cutoff freq");
  assert(beekapoo::labelCase("Cutoff Freq", 1)=="CUTOFF FREQ");
  {
    using beekapoo::TitleCapitalization;
    int counts[4]{};uint64_t seeds[4]{};
    for(uint64_t seed=0;seed<10000;++seed) {
      int mode=int(beekapoo::titleCapitalization(seed));++counts[mode];seeds[mode]=seed;
      auto name=beekapoo::titleCase("moss / reed-7",seed);
      assert(name==beekapoo::titleCase("moss / reed-7",seed));
      assert(beekapoo::labelCase(name,0)=="moss / reed-7");
    }
    for(int i=0;i<3;++i)assert(counts[i]>2800&&counts[i]<3800);
    assert(counts[3]>100&&counts[3]<300);
    assert(beekapoo::titleCase("Moss / REED-7",seeds[int(TitleCapitalization::Lower)])=="moss / reed-7");
    assert(beekapoo::titleCase("Moss / REED-7",seeds[int(TitleCapitalization::Upper)])=="MOSS / REED-7");
    assert(beekapoo::titleCase("moss / REED-7, fox's den",seeds[int(TitleCapitalization::Title)])=="Moss / Reed-7, Fox's Den");
    assert(beekapoo::titleCase("éclair / λ 42",seeds[int(TitleCapitalization::Upper)])=="éCLAIR / λ 42");
  }
  assert(beekapoo::abbreviatedLabel("CHANNEL 3 CV")=="Ch3 CV");
  {
    auto choices=beekapoo::labelAlternatives("Channel 3 CV");
    assert(std::find(choices.begin(),choices.end(),"CV3")!=choices.end());
  }
  assert(beekapoo::abbreviatedLabel("1V/OCTAVE PITCH")=="Pitch");
  assert(beekapoo::abbreviatedLabel("Unusual control")=="Unusual control");
  for(auto example:std::vector<std::pair<std::string,std::string>>{
      {"Linear frequency modulation","Lin FM"}, {"End of cycle","EOC"},
      {"Right channel 12","R Ch12"}, {"Sample & hold","S&H"},
      {"Threshold","Thresh"},{"Low frequency oscillator","LFO"},
      {"Stereo width","Width"},{"Trigger","Trig"},{"Probability","Prob"}})
    assert(beekapoo::abbreviatedLabel(example.first)==example.second);
  auto has=[](const std::string& name,const std::string& target) {
    auto choices=beekapoo::labelAlternatives(name,true);
    return std::find(choices.begin(),choices.end(),target)!=choices.end();
  };
  assert(has("Channel 12 CV input","CV12"));
  assert(has("FREQUENCY_MODULATION","FM"));
  assert(has("High-pass filter input","HP"));
  assert(has("Left clock input","L Clk"));
  assert(has("Hold - overrides control when patched","Hold"));
  assert(has("Channel #12 frequency","Ch12 Freq"));
  assert(has("Cutoff frequency","Cutoff"));
  assert(has("Left signal input", "L Sig"));
  assert(has("Control voltage output", "CV"));
  assert(has("Highpass", "HP"));
  assert(has("Lowpass", "LP"));
  assert(has("Bandpass", "BP"));
  assert(has("CV Attenuator", "CV Atten"));
  assert(has("CV Attenuversion", "CV Attv"));
  assert(has("Root note", "Root"));
  assert(has("Number of steps", "Steps"));
  assert(has("Crossfade", "Xfade"));
  assert(has("Sidechain", "Sidech"));
  assert(has("Playback speed", "Play Speed"));
  assert(has("Clock divider", "Clk Div"));
  assert(has("Full-wave rectified output", "Full Rect"));
  assert(has("Half-wave rectified output", "Half Rect"));
  auto stateHas = [](const std::string& state, const std::string& target,
                     bool binary = false) {
    auto choices = beekapoo::switchStateAlternatives(state, binary);
    assert(choices.front() == state);
    return std::find(choices.begin(), choices.end(), target) != choices.end();
  };
  assert(stateHas("Continuous / One-shot", "Cont / 1-Shot"));
  assert(stateHas("Momentary / Toggle / Latch", "Mom / Tog / Latch"));
  assert(stateHas("Linear / Exponential / Logarithmic", "Lin / Exp / Log"));
  assert(stateHas("Track & Hold", "T&H"));
  assert(stateHas("Pre-fader", "Pre") && stateHas("Post-fader", "Post"));
  assert(!has("Pre-fader", "Pre"));
  assert(stateHas("Major / Minor / Chromatic", "Maj / Min / Chrom"));
  assert(stateHas("Enabled", "On", true) && stateHas("Disabled", "Off", true));
  assert(!stateHas("Enabled", "On") && !has("Enabled", "On"));
  assert(stateHas("-5 to +5 volts", "-5 to +5 V"));
  for(const auto& label:beekapoo::labelAliases()) {
    assert(!beekapoo::abbreviatedLabel(label.full).empty());
    // Do not replace dictionary fragments inside an unrelated word.
    assert(beekapoo::abbreviatedLabel(std::string("z")+label.full+"z").front()=='z');
  }
  for(float width:{20.f,22.f,24.f,30.f,42.f,80.f})
    for(float height:{64.f,80.f,120.f}) {
      auto cell=beekapoo::planPortCell(width,height,true);
      assert(cell.label.h>=10&&cell.label.w>=14);
      assert(cell.fontSize>=8);
    }

  std::set<std::string> destinations;
  std::set<int> counts, mixerOutputs, mixerChannels;
  std::set<std::pair<int,int>> exposedCounts;
  for(unsigned seed=0;seed<10000;++seed) {
    TestPlanner planner(seed);
    auto p=planner.make();
    assert(planner.validate(p).empty());
    assert(p.modules.size()>=3 && p.modules.size()<=11);
    assert(p.inputs.size()<=3 && p.outputs.size()>=1 && p.outputs.size()<=3);
    exposedCounts.insert({int(p.inputs.size()),int(p.outputs.size())});
    counts.insert(int(p.modules.size()));
    for(auto e:p.outputs)for(const auto& out:library()[p.modules[e.node]].outputs)if(out.port==e.port)assert(out.exposeWeight>0);
    for(auto e:p.inputs) destinations.insert(std::string(library()[p.modules[e.node]].slug)+":"+std::to_string(e.port));
    for(auto c:p.cables) {
      if(p.modules[c.from.node]==7) mixerOutputs.insert(c.from.port);
      if(p.modules[c.to.node]==7&&c.to.port>=1&&c.to.port<=4)mixerChannels.insert(c.to.port);
    }
    // Independent checks of the musically relevant channels and waveforms.
    auto inputUsed=[&](int node,int port){for(auto c:p.cables)if(c.to==Endpoint{node,port})return true;return false;};
    auto outputUsed=[&](int node,int port){for(auto e:p.outputs)if(e==Endpoint{node,port})return true;for(auto c:p.cables)if(c.from==Endpoint{node,port})return true;return false;};
    for(auto e:p.parameters) {
      auto type=p.modules[e.node];
      if((type==0||type==1)&&e.port==5)assert(outputUsed(e.node,3));
      if(type==7&&e.port>0)assert(inputUsed(e.node,e.port));
    }
    for(int node=0;node<int(p.modules.size());++node)
      if(p.modules[node]==7)assert(outputUsed(node,0));
    auto checkInput=[&](Endpoint e) {
      auto type=p.modules[e.node];
      if((type==0||type==1)&&e.port==3)assert(outputUsed(e.node,3));
      if(type==7&&e.port>=5)assert(inputUsed(e.node,e.port-4));
    };
    for(auto e:p.inputs)checkInput(e);
    for(auto c:p.cables)checkInput(c.to);
    if(p.modules[p.outputs[0].node]==7)mixerOutputs.insert(p.outputs[0].port);
    // Removing a required input must fail even though the module still has
    // an output cable and can have CV patched into it.
    for(size_t i=0;i<p.cables.size();++i) {
      auto c=p.cables[i]; bool required=false;
      for(const auto& o:library()[p.modules[c.to.node]].outputs) {
        if(!outputUsed(c.to.node,o.port))continue;
        for(const auto& r:o.requirements) {
          bool contains=false,alternative=false;
          for(int port:r.anyOf) {
            contains|=port==c.to.port;
            alternative|=port!=c.to.port&&inputUsed(c.to.node,port);
          }
          required|=contains&&!alternative;
        }
      }
      if(required) { auto broken=p;broken.cables.erase(broken.cables.begin()+i);assert(!planner.validate(broken).empty()); }
    }
  }
  for(int inputs=1;inputs<=3;++inputs)for(int outputs=1;outputs<=3;++outputs)
    assert(exposedCounts.count({inputs,outputs}));
  assert(counts.size()==9 && destinations.size()>15 && mixerOutputs.count(0)&&std::all_of(mixerOutputs.begin(),mixerOutputs.end(),[](int id){return id>=0&&id<=2;}) && mixerChannels==std::set<int>({1,2}));
  // Formerly filtered inputs must be reachable in generated patches too.
  for (const auto* port : {"VCO:2", "VCF:2", "Delay:1", "Delay:3", "Delay:5", "ADSR:5"})
    assert(destinations.count(port));
  TestPlanner planner(1);
  Plan mixer; mixer.modules={0,7};mixer.outputs={{1,2}};mixer.cables={{{0,0},{1,5}}};
  assert(!planner.validate(mixer).empty()); // CV is not a signal input.
  mixer.cables={{{0,0},{1,1}}};assert(!planner.validate(mixer).empty()); // Wrong direct channel.
  mixer.cables={{{0,0},{1,2}}};assert(!planner.validate(mixer).empty()); // Skip-first-channel rejected.
  planner.orderChannels(mixer);assert(planner.validate(mixer).empty());
  assert(mixer.outputs[0].port==1&&mixer.cables[0].to.port==1);
  mixer.outputs={{1,0}};assert(!planner.validate(mixer).empty()); // IN1 alone is insufficient for MIX.
  mixer.cables.push_back({{0,1},{1,5}});assert(!planner.validate(mixer).empty()); // CV1 cannot substitute for IN2.
  mixer.cables.back().to.port=2;assert(planner.validate(mixer).empty()); // IN1 + IN2.
  mixer.parameters={{1,3}};assert(!planner.validate(mixer).empty());
  mixer.parameters={{1,1}};assert(planner.validate(mixer).empty());
  mixer.inputs={{1,7}};assert(!planner.validate(mixer).empty());
  mixer.inputs={{1,5}};assert(planner.validate(mixer).empty());
  for(const char* slug:{"8vert","Mutes","Pulses","SHASR","Mixer","VCMixer"}) {
    std::vector<Spec> specs{library()[0],portLibrary().at({"Fundamental",slug})};
    TestPlanner ordered(1,specs);
    const auto& rows=specs[1].channels;
    Plan p;p.modules={0,1};
    auto last=rows.back();
    if(!last.inputs.empty())p.cables.push_back({{0,0},{1,last.inputs[0]}});
    if(!last.outputs.empty())p.outputs.push_back({1,last.outputs[0]});
    if(!last.parameters.empty())p.parameters.push_back({1,last.parameters[0]});
    ordered.orderChannels(p);
    if(!last.inputs.empty())assert(p.cables[0].to.port==rows[0].inputs[0]);
    if(!last.outputs.empty())assert(p.outputs[0].port==rows[0].outputs[0]);
    if(!last.parameters.empty())assert(p.parameters[0].port==rows[0].parameters[0]);
  }
  {
    std::vector<Spec> specs{portLibrary().at({"Fundamental","Pulses"}),library()[3]};
    TestPlanner manual(1,specs);
    auto p=manual.make(3);assert(!p.modules.empty()&&manual.validate(p).empty());
    assert(!manual.requiredParameters(p).empty());
    auto required=manual.requiredParameters(p).front();
    p.parameters.erase(std::remove(p.parameters.begin(),p.parameters.end(),required),p.parameters.end());
    assert(!manual.validate(p).empty());
  }
  // PWM input/parameter are both conditional on the square output.
  for(int type:{0,1}) {
    Plan oscillator;oscillator.modules={type};oscillator.outputs={{0,0}};
    oscillator.parameters={{0,5}};assert(!planner.validate(oscillator).empty());
    oscillator.outputs={{0,3}};assert(planner.validate(oscillator).empty());
    oscillator.inputs={{0,3}};assert(planner.validate(oscillator).empty());
    oscillator.parameters.clear();oscillator.outputs={{0,1}};
    assert(!planner.validate(oscillator).empty());
  }
  for (ExposureCounts counts : {ExposureCounts{0,0,0}, {1,1,1}, {3,1,4}, {5,4,10}, {16,8,32}, {3,0,5}})
    for (unsigned seed=1;seed<=60;++seed) {
      TestPlanner exact(seed);
      auto p=exact.make(0, &counts);
      assert(!p.modules.empty() && exact.validate(p).empty());
      assert(int(p.inputs.size())==counts.inputs && int(p.outputs.size())==counts.outputs && int(p.parameters.size())==counts.parameters);
      for (auto* endpoints : {&p.inputs, &p.outputs, &p.parameters}) {
        std::set<std::pair<int,int>> unique;
        for (auto e:*endpoints) assert(unique.insert({e.node,e.port}).second);
      }
    }
  std::cout << "Beekapoo planner: 10000 patches, required inputs and output reachability passed\n";
}
