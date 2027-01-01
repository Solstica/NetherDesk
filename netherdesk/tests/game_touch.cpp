// Actual production GameInput + ordinary key edge ownership, no Android hardware.
#include <mobile_game_input.h>
#include <cassert>
#include <iostream>
#include <utility>
#include <vector>
using namespace crossdesk;
using namespace crossdesk::mobile_controller;
int main() {
  GameInput game;
  GamePointer pointer{true, .5f, .5f};
  std::set<int> ordinary;
  std::vector<std::pair<int,bool>> keys;
  std::vector<MouseFlag> mouse_edges;
  auto collect = [&](const RemoteAction& a) {
    if (!ForwardGameKeyboardEdge(a, ordinary)) return;
    if (a.type==keyboard) keys.emplace_back(int(a.k.key_value), a.k.flag==key_down);
    else if (a.type==mouse) mouse_edges.push_back(a.m.flag);
  };
  auto touch = [&](int id,float x,float y,int key) {
    game.Update(static_cast<GameControl>(id),x,y,key,pointer,collect);
  };
  auto physical = [&](int key,bool down) {
    if (TrackOrdinaryKeyboardEdge(game,ordinary,key,down)) keys.emplace_back(key,down);
  };
  // Multiple independent fingers with same key send just one press/release.
  touch(3,1,0,'C'); touch(4,1,0,'C'); touch(3,0,0,0);
  assert(keys.size()==1 && keys.back()==std::make_pair(int('C'),true));
  touch(4,0,0,0);
  assert(keys.size()==2 && keys.back()==std::make_pair(int('C'),false));
  keys.clear();
  // Direction + dash + grab independent, release on reset as for cancel/exit.
  const int arrows = 38 | (37<<8) | (40<<16) | (39<<24);
  touch(1,1,-1,arrows); touch(3,1,0,'X'); touch(4,1,0,'Z');
  assert(game.Holds(38)&&game.Holds(39)&&game.Holds('X')&&game.Holds('Z'));
  touch(0,0,0,0); assert(game.HeldBindings().empty()&&keys.size()==8);
  // Both physical first and touch first, with normal repeat semantics unchanged.
  keys.clear(); physical('W',true); touch(3,1,0,'W'); physical('W',false);
  assert(keys.size()==1&&game.Holds('W')); touch(3,0,0,0);
  assert(keys.size()==2&&keys.back()==std::make_pair(int('W'),false));
  keys.clear(); touch(3,1,0,'W'); physical('W',true); touch(0,0,0,0);
  assert(keys.size()==1&&ordinary.count('W')==1);
  physical('W',false); assert(keys.size()==2&&keys.back()==std::make_pair(int('W'),false));
  // Generic and right-side modifiers are distinct wire codes, no remapping.
  keys.clear(); physical(0xA1,true); touch(3,1,0,16); touch(3,0,0,0); physical(0xA1,false);
  assert(keys.size()==4);
  // Existing normal physical repeat is not accidentally filtered.
  keys.clear(); physical('R',true);physical('R',true);physical('R',false);assert(keys.size()==3);
  // Two game buttons mapped to LMB acquire/release once.
  touch(3,1,0,-1);touch(5,1,0,-1);touch(3,0,0,0);touch(5,0,0,0);
  assert(mouse_edges.size()==2&&mouse_edges[0]==left_down&&mouse_edges[1]==left_up);
  assert(game.HeldBindings().empty()&&ordinary.empty());
  std::cout<<"PASS native game hold/dual input/reset edges\n";
}
