#include "file_transfer_core.h"
#include <cassert>
#include <iostream>
#include <vector>
#include <filesystem>
#include <fstream>
using namespace crossdesk;
using namespace crossdesk::file_transfer;
int main(int argc,char** argv) {
  assert(argc==2);
  const auto dir=std::filesystem::path(argv[1])/"receipt";
  assert(std::filesystem::create_directory(dir));
  std::vector<ReceiveState> states;
  Session receiver([](const char*,const char*,size_t){return 0;},
      Session::Progress{}, {}, [&](const ReceiveState& s){states.push_back(s);});
  receiver.SetDirectory(dir);
  const std::string name="report.txt";
  {std::ofstream prior(dir/name); prior<<"original";}
  auto chunk=EncodeFileChunk(1,0,4,"ab",2,&name,true,false);
  assert(receiver.Receive(chunk.data(),chunk.size()));
  assert(states.back().status==ReceiveStatus::Receiving && states.back().published_path.empty());
  chunk=EncodeFileChunk(1,2,4,"cd",2,nullptr,false,true);
  assert(receiver.Receive(chunk.data(),chunk.size()));
  assert(states.back().status==ReceiveStatus::Completed);
  const auto path=states.back().published_path;
  assert(path.parent_path()==dir && path.filename()!=name);
  std::ifstream file(path); std::string content; file>>content;
  assert(content=="abcd"); file.close();
  std::ifstream previous(dir/name); previous>>content; assert(content=="original"); previous.close();
  chunk=EncodeFileChunk(2,0,4,"ab",2,&name,true,false);
  assert(receiver.Receive(chunk.data(),chunk.size()));
  receiver.CancelReceive(2);
  assert(states.back().status==ReceiveStatus::Cancelled && states.back().published_path.empty());
  chunk=EncodeFileChunk(3,0,4,"ab",2,&name,true,false);
  assert(receiver.Receive(chunk.data(),chunk.size()));
  assert(!receiver.Receive(chunk.data(),chunk.size()));
  assert(states.back().status==ReceiveStatus::Failed && states.back().published_path.empty());
  chunk=EncodeFileChunk(4,0,0,"",0,&name,true,true);
  assert(receiver.Receive(chunk.data(),chunk.size()));
  assert(states.back().status==ReceiveStatus::Completed && std::filesystem::file_size(states.back().published_path)==0);
  assert(std::filesystem::exists(path)); // cancellation/failed/empty receipt never overwrites earlier successful transfer
  std::cout<<"PASS: real shared receiver, publication-only path; collision preservation, partial, cancelled, duplicate rejection, empty file\n";
}
