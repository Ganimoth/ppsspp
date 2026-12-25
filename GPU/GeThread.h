#pragma once

// Runs the GE (display lists) on its own thread, in parallel with the emulated CPU.
//
// The CPU thread queues work here in the order it would otherwise have done it. The worker owns all GPU
// state (GPUCommon, gstate, gstate_c, the draw engine and the caches) while anything is queued. The CPU
// thread gets it back by waiting for the queue to run dry, which going through the global gpu pointer
// does automatically (GPUPointer in GPU.h), so code that isn't aware of the thread stays correct.
//
// The worker can't touch CoreTiming or the kernel. The interrupts and sync events that lists cause are
// collected, and scheduled by the CPU thread when it notices that the queue is done.

#include <atomic>
#include <condition_variable>
#include <mutex>
#include <thread>
#include <vector>

#include "Common/CommonTypes.h"
#include "Core/HLE/sceDisplay.h"
#include "GPU/GPU.h"
#include "GPU/GPUDefinitions.h"

class GPUCommon;

class GeThread {
public:
	enum class JobType : u8 {
		RUN,         // Run whatever is in the display list queue.
		STALL,       // Move a list's stall address, then run.
		INVALIDATE,  // Texture cache invalidation.
		FRAME,       // PSPFrame.
	};

	struct Job {
		JobType type;
		GPUInvalidationType invalidationType;
		int listOrSize;
		u32 addr;
		u64 ticks;  // Emulated time at which this was queued.
		DisplayPaceInfo pace;
	};

	struct Result {
		bool interrupt;  // Otherwise a sync event.
		GPUSyncType syncType;
		int listid;
		u32 pc;
		u32 cmd;
		u64 ticks;
	};

	explicit GeThread(GPUCommon *gpu);
	~GeThread();

	// All of these are for the CPU thread only, except for WaitIdle().

	// A lazy job doesn't wake up a sleeping worker: it runs when the next one that does comes, at the next
	// Poll() or when someone waits, whichever is first. For work that's too small to be worth it.
	void Push(const Job &job, bool lazy);
	// Whether there's something that hasn't been done yet.
	bool Busy() const { return done_.load(std::memory_order_acquire) != pushed_; }
	// Waits for the queue to run dry, and schedules what came out of it.
	void Sync();
	// Same, but only if that doesn't mean waiting. Called on every CoreTiming slice.
	void Poll();
	// Whether what's queued is known to not be done, as far as the game can tell, for some time still.
	bool KnownToTakeLonger() const;
	void EnterRunLoop();
	void LeaveRunLoop();
	// Waits for what the worker has been allowed to start. Any thread.
	void WaitIdle();

	// Worker only.
	void AddResult(const Result &result) { results_.push_back(result); }
	static bool IsCurrent();

private:
	void Loop();
	void Wake();
	void Release();
	void ApplyResults();

	enum { QUEUE_SIZE = 1024 };  // Power of two.

	GPUCommon *gpu_;
	Job jobs_[QUEUE_SIZE];
	// Counts of all jobs ever: queued, allowed to run, and done.
	u32 pushed_ = 0;
	alignas(64) std::atomic<u32> released_{0};
	alignas(64) std::atomic<u32> done_{0};
	std::atomic<bool> sleeping_{false};
	std::atomic<int> waiters_{0};
	bool inRunLoop_ = false;
	// Emulated time at which the CPU has to wait for what's queued, or 0.
	u64 syncByTicks_ = 0;
	// What's queued looks busy to the game until then at least, or 0.
	u64 busyUntilTicks_ = 0;
	bool quit_ = false;
	// Handed over with done_.
	std::vector<Result> results_;

	std::mutex mutex_;
	std::condition_variable wakeCond_;
	std::condition_variable doneCond_;
	std::thread thread_;
};
