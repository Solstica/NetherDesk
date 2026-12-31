// Test-only logger sink. The production estimator/prober code is unchanged.
#pragma once
namespace minirtc_replay { template<typename... T> inline void Ignore(T&&...) {} }
#define LOG_TRACE(...) ::minirtc_replay::Ignore(__VA_ARGS__)
#define LOG_DEBUG(...) ::minirtc_replay::Ignore(__VA_ARGS__)
#define LOG_INFO(...) ::minirtc_replay::Ignore(__VA_ARGS__)
#define LOG_WARN(...) ::minirtc_replay::Ignore(__VA_ARGS__)
#define LOG_ERROR(...) ::minirtc_replay::Ignore(__VA_ARGS__)
#define LOG_FATAL(...) ::minirtc_replay::Ignore(__VA_ARGS__)
#ifdef ND_LAB_DEBUG
#include <cstring>
#include <iostream>
namespace minirtc_replay {
template<typename... T> inline void Trace(const char* f,T&&... values) {
  if (std::strncmp(f,"BWE state:",10) && std::strncmp(f,"Probe state:",12) &&
      std::strncmp(f,"Relay probe backoff:",20) &&
      std::strncmp(f,"Probe cluster created:",22) &&
      std::strncmp(f,"Switch to HOLD.",15) && std::strncmp(f,"NetherDesk",10) &&
      std::strncmp(f,"Probe feedback accepted:",24) && std::strncmp(f,"Probe feedback rejected:",24) &&
      std::strncmp(f,"Probe send completed:",21) &&
      std::strncmp(f,"Relay probe adopted:",20))return;
  std::cerr<<f;
  ((std::cerr<<" | "<<values),...);
  std::cerr<<"\n";
}
}
#undef LOG_DEBUG
#define LOG_DEBUG(...) ::minirtc_replay::Trace(__VA_ARGS__)
#endif
