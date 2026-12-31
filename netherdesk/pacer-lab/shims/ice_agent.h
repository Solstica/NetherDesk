// Test only: production PacedSender stores an unused nullable shared_ptr<IceAgent>.
// The actual send callback is attached to the synthetic channel; no ICE is used.
#pragma once
namespace minirtc { class IceAgent; }
