#include <mobile_game_layout.h>
#include <nlohmann/json.hpp>
#include <cassert>
#include <cmath>
#include <iostream>
using nlohmann::json;
using crossdesk::mobile_controller::UpdateGameLayout;
static json run(json q) {
  q["game_presets"]=true;
  if (!q.contains("w")) q["w"]=1280;
  if (!q.contains("h")) q["h"]=800;
  return json::parse(UpdateGameLayout(q.dump()));
}
static json act(const json& prev,const char* op,int id=0,int key=0,json extra=json::object()) {
  extra["saved"]=prev["saved"];extra["op"]=op;extra["id"]=id;extra["key"]=key;return run(extra);
}
static void checkBounds(const json& result,double w,double h) {
  for (auto& c: result["controls"]) {
    double x=c["x"],y=c["y"],r=c["radius"];
    assert(x-r>=0&&y-r>=0&&x+r<=w&&y+r<=h);
  }
}
int main() {
  auto r=run(json::object());
  assert(r["names"].size()==4&&r["names"][r["active"].get<int>()]=="Minecraft (Java)");
  assert((r["dirs"]==json::array({87,65,83,68})));
  assert(r["controls"].size()==9);checkBounds(r,1280,800);
  auto c=act(r,"preset",2);
  assert(c["names"][c["active"].get<int>()]=="Celeste");
  assert((c["dirs"]==json::array({38,37,40,39})));
  assert(c["controls"].size()==5&&c["deadZone"]==22&&c["stickMode"]==8);
  assert(c["controls"][1]["key"]=='C'&&c["controls"][2]["key"]=='X'&&c["controls"][3]["key"]=='Z');
  c=act(c,"stickOptions",0,0,{{"deadZone",35},{"stickMode",4}});
  assert(c["deadZone"]==35&&c["stickMode"]==4);
  auto invalid=act(c,"stickOptions",0,0,{{"deadZone",80},{"stickMode",3}});
  assert(invalid["saved"]==c["saved"]);
  // Saved manual position survives rotation, edit, and selection of named preset.
  c=act(c,"move",4,0,{{"x",900},{"y",320}});
  auto rotated=run({{"saved",c["saved"]},{"w",800},{"h",1280}});
  checkBounds(rotated,800,1280);assert(rotated["saved"]==c["saved"]);
  c=act(c,"bind",4,'V');auto again=act(c,"preset",2);
  assert(again["saved"]==c["saved"]&&again["controls"][2]["key"]=='V');
  // A preexisting custom profile has no new fields and no automatic overwrite.
  json old={{"active",0},{"profiles",json::array({{{"name","Mine"},{"dirs",json::array({87,65,83,68})},{"has_stick",true},{"stick",json::array({-1,-1})},{"buttons",json::array({json::array({65,500,500,100,true})})}}})}};
  auto migrated=run({{"saved",old.dump()}});
  assert(migrated["names"].size()==1&&migrated["names"][0]=="Mine"&&migrated["controls"][1]["key"]==65);
  auto added=act(migrated,"preset",1);
  assert(added["names"].size()==2 && added["names"][0]=="Mine");
  assert(act(added,"select",0)["controls"][1]["key"]==65);
  std::cout<<"PASS native game layout presets/options/legacy/rotation/non-overwrite\n";
}
