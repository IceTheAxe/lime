#include <system/System.h>


namespace lime {


	#ifdef LIME_HASHLINK
	bool System::_isHL = (hl_nan () != 0);
	#else
	bool System::_isHL = false;
	#endif


	// Blocking calls nest, such as opening a file while a video opens, but
	// hxcpp tracks one level, so only the outermost pair reaches it
	static thread_local int gcBlockingDepth = 0;
	// 只有真正由本层进入 free zone 时才需要退出。
	// 外层已经有 hxcpp 的 AutoGCFreeZone 占着时（例如 lime_image_load_file 调
	// PNG::Decode 的那条链），gc_enter_blocking() → hx::EnterGCFreeZone() 不会检查现场，
	// 内层这一对 Exit 会把外层的状态一起关掉；外层析构再 ExitGCFreeZone 就命中
	// CriticalGCError("GCFree Zone mismatch") → SIGTRAP（iOS 上表现为点开即闪退）。
	// 用 try 版本记录"这次是不是我进去的"，没进去就绝不退出。
	static thread_local bool gcBlockingEntered = false;


	// Both collectors wait for every thread they know of to stop, unless it
	// has said it is blocked in native code, where it can't stop
	void System::GCEnterBlocking () {

		if (gcBlockingDepth++ == 0) {

			#ifdef LIME_HASHLINK
			if (_isHL) {

				hl_blocking (true);
				return;

			}
			#endif

			gcBlockingEntered = gc_try_blocking ();

		}

	}


	void System::GCExitBlocking () {

		if (--gcBlockingDepth == 0) {

			#ifdef LIME_HASHLINK
			if (_isHL) {

				hl_blocking (false);
				return;

			}
			#endif

			if (gcBlockingEntered) gc_try_unblocking ();
			gcBlockingEntered = false;

		}

	}


	#ifdef LIME_HASHLINK
	void* System::GCAllocateBytes (int size) {

		// Not on a thread the collector doesn't know of, which it would stop at
		if (!_isHL || size <= 0 || !hl_get_thread ()) return 0;

		// Nor while this thread has said it is blocked in native code, so it leaves
		// for the allocation, however deep it is, and comes back
		int depth = gcBlockingDepth;

		if (depth > 0) {

			gcBlockingDepth = 0;
			hl_blocking (false);

		}

		void* data = hl_gc_alloc_noptr (size);

		if (depth > 0) {

			hl_blocking (true);
			gcBlockingDepth = depth;

		}

		return data;

	}
	#endif


	void System::GCTryEnterBlocking () {

		if (!_isHL) {

			// TODO: Only supported in HXCPP 4.3
			// gc_try_blocking ();

		}

	}


	void System::GCTryExitBlocking () {

		if (!_isHL) {

			// TODO: Only supported in HXCPP 4.3
			//gc_try_unblocking ();

		}

	}


	int System::GCLeaveBlocking () {

		int depth = gcBlockingDepth;

		if (depth > 0) {

			// The outermost exit is the one that reaches the collector
			gcBlockingDepth = 1;
			GCExitBlocking ();

		}

		return depth;

	}


	void System::GCReturnBlocking (int depth) {

		if (depth > 0) {

			GCEnterBlocking ();
			gcBlockingDepth = depth;

		}

	}


}
