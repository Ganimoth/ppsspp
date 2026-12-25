#include "ppsspp_config.h"

#include "Common/Thread/ThreadUtil.h"
#include "Core/Core.h"
#include "Core/CoreTiming.h"
#include "Core/HLE/sceGe.h"
#include "Core/MIPS/MIPS.h"
#include "Core/System.h"
#include "GPU/GPUCommon.h"
#include "GPU/GeThread.h"

#if defined(__aarch64__) || defined(__arm__)
#define GE_THREAD_YIELD() __asm__ volatile("yield")
#else
#define GE_THREAD_YIELD() std::this_thread::yield()
#endif

std::atomic<bool> g_geThreadActive;

static thread_local bool t_isGeThread;
// The thread that queues the work, the only one that may schedule events.
static thread_local bool t_isCpuThread;

// How often to look for more work, or for the end of it, before sleeping. Going to sleep and waking up
// again takes tens of microseconds, and small jobs tend to come in groups.
static constexpr int SPIN_COUNT = 2000;

// With the GE looking slow (DisplayPaceInfo::limitTo30), games may get to overwrite a list before it's done
// according to them. So don't let the CPU get further ahead than this, about what a list takes on a PSP.
static constexpr int PACED_LEAD_US = 16000;
// Or until the frame is done, for games that are known not to (PaceToBeforeVblank).
static constexpr int PACED_OVERLAP_LEAD_US = 33000;

GeThread::GeThread(GPUCommon *gpu) : gpu_(gpu) {
	results_.reserve(16);
	thread_ = std::thread([this] { Loop(); });
}

GeThread::~GeThread() {
	WaitIdle();
	{
		std::lock_guard<std::mutex> guard(mutex_);
		quit_ = true;
	}
	wakeCond_.notify_one();
	thread_.join();
	g_geThreadActive.store(false);
}

bool GeThread::IsCurrent() {
	return t_isGeThread;
}

void GeThread::Loop() {
	SetCurrentThreadName("GE");
	t_isGeThread = true;

	u32 done = 0;
	while (true) {
		for (int i = 0; i < SPIN_COUNT && released_.load(std::memory_order_acquire) == done; i++) {
			GE_THREAD_YIELD();
		}
		if (released_.load(std::memory_order_acquire) == done) {
			std::unique_lock<std::mutex> lock(mutex_);
			// Pairs with Push(), which writes released_ before looking at sleeping_: one of us sees the other.
			sleeping_.store(true, std::memory_order_seq_cst);
			wakeCond_.wait(lock, [&] { return quit_ || released_.load(std::memory_order_seq_cst) != done; });
			sleeping_.store(false, std::memory_order_relaxed);
			if (quit_) {
				return;
			}
		}

		gpu_->RunGeThreadJob(jobs_[done & (QUEUE_SIZE - 1)]);

		done_.store(++done, std::memory_order_seq_cst);
		if (waiters_.load(std::memory_order_seq_cst) != 0) {
			// Taking the lock makes sure that the waiter is either not yet checking, or asleep already.
			std::lock_guard<std::mutex> guard(mutex_);
			doneCond_.notify_all();
		}
	}
}

void GeThread::Wake() {
	if (sleeping_.load(std::memory_order_seq_cst)) {
		{
			std::lock_guard<std::mutex> guard(mutex_);
		}
		wakeCond_.notify_one();
	}
}

void GeThread::Release() {
	released_.store(pushed_, std::memory_order_seq_cst);
	Wake();
}

void GeThread::Push(const Job &job, bool lazy) {
	t_isCpuThread = true;
	if (pushed_ - done_.load(std::memory_order_acquire) == QUEUE_SIZE) {
		// Only to make room. There's always something to come after this, so results can wait.
		Release();
		WaitIdle();
	}
	if (job.pace.limitTo30 && syncByTicks_ == 0) {
		syncByTicks_ = job.ticks + usToCycles(PSP_CoreParameter().compat.flags().PaceToBeforeVblank ? PACED_OVERLAP_LEAD_US : PACED_LEAD_US);
		if (job.type == JobType::RUN && !Busy()) {
			busyUntilTicks_ = __DisplayGetPacedFrameEnd(job.ticks, job.pace);
		}
	}
	jobs_[pushed_ & (QUEUE_SIZE - 1)] = job;
	pushed_++;
	g_geThreadActive.store(true, std::memory_order_relaxed);
	if (!inRunLoop_ || coreState == CORE_NEXTFRAME) {
		// We're about to leave the run loop to present a frame, and would only have to wait for this first.
		// Keep it for when we're back instead.
		return;
	}
	if (lazy) {
		released_.store(pushed_, std::memory_order_seq_cst);
	} else {
		Release();
	}
}

void GeThread::WaitIdle() {
	const u32 target = released_.load(std::memory_order_acquire);
	auto reached = [&] { return (s32)(done_.load(std::memory_order_seq_cst) - target) >= 0; };
	if (reached()) {
		return;
	}
	// For lazy jobs.
	Wake();
	for (int i = 0; i < SPIN_COUNT; i++) {
		if (reached()) {
			return;
		}
		GE_THREAD_YIELD();
	}
	std::unique_lock<std::mutex> lock(mutex_);
	waiters_.fetch_add(1, std::memory_order_seq_cst);
	doneCond_.wait(lock, reached);
	waiters_.fetch_sub(1, std::memory_order_relaxed);
}

void GeThread::Sync() {
	if (Busy()) {
		if (inRunLoop_) {
			Release();
		}
		WaitIdle();
	}
	syncByTicks_ = 0;
	busyUntilTicks_ = 0;
	// Outside the run loop, there may be something left for the next time it runs.
	g_geThreadActive.store(Busy(), std::memory_order_relaxed);
	ApplyResults();
}

void GeThread::Poll() {
	if (!Busy()) {
		syncByTicks_ = 0;
		busyUntilTicks_ = 0;
		g_geThreadActive.store(false, std::memory_order_relaxed);
		ApplyResults();
	} else if (coreState != CORE_NEXTFRAME) {
		if (syncByTicks_ != 0 && CoreTiming::GetTicks(currentMIPS) >= syncByTicks_) {
			Sync();
			return;
		}
		// For lazy jobs.
		Release();
	}
}

bool GeThread::KnownToTakeLonger() const {
	const u64 now = CoreTiming::GetTicks(currentMIPS);
	return Busy() && now < syncByTicks_ && now < busyUntilTicks_;
}

void GeThread::EnterRunLoop() {
	inRunLoop_ = true;
	if (Busy()) {
		Release();
	}
}

void GeThread::LeaveRunLoop() {
	inRunLoop_ = false;
	if (g_geThreadActive.load(std::memory_order_relaxed)) {
		Sync();
	}
}

void GeThread::ApplyResults() {
	// The CPU may have run past the time the GE got done at. That can't be changed anymore, so make it look
	// like the GE got done just now: a wait for the drawing must not return before the finish callback has run.
	const u64 earliest = CoreTiming::GetTicks(currentMIPS) + 100;
	for (const Result &result : results_) {
		const u64 ticks = std::max(result.ticks, earliest);
		if (result.interrupt) {
			__GeTriggerInterrupt(result.listid, result.pc, result.cmd, ticks);
		} else {
			if (ticks != result.ticks) {
				gpu_->DelaySync(result.syncType, result.listid, ticks);
			}
			__GeTriggerSync(result.syncType, result.listid, ticks);
		}
	}
	results_.clear();
	__DisplayFinishDeferredFlip();
}

void GeThreadSync() {
	if (t_isGeThread) {
		return;
	}
	GeThread *thread = gpu.Unsynced() ? gpu.Unsynced()->GetGeThread() : nullptr;
	if (!thread) {
		return;
	}
	if (t_isCpuThread) {
		thread->Sync();
	} else {
		thread->WaitIdle();
	}
}

static GeThread *GetGeThread() {
	return gpu.Unsynced() ? gpu.Unsynced()->GetGeThread() : nullptr;
}

bool GeThreadBusy() {
	return g_geThreadActive.load(std::memory_order_relaxed) && GetGeThread()->Busy();
}

void GeThreadPoll() {
	if (GeThread *thread = GetGeThread()) {
		thread->Poll();
	}
}

bool GeThreadKnownToTakeLonger() {
	const GeThread *thread = GetGeThread();
	return thread && thread->KnownToTakeLonger();
}

void GeThreadBeforeIdle() {
	if (__GeMayWakeThreads() && !GeThreadKnownToTakeLonger()) {
		GeThreadSync();
	}
}

void GeThreadEnterRunLoop() {
	if (GeThread *thread = GetGeThread()) {
		thread->EnterRunLoop();
	}
}

void GeThreadLeaveRunLoop() {
	if (GeThread *thread = GetGeThread()) {
		thread->LeaveRunLoop();
	}
}

void GeThreadFinish() {
	GeThreadEnterRunLoop();
	GeThreadLeaveRunLoop();
}
