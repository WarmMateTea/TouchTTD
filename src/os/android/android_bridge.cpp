/*
 * This file is part of OpenTTD.
 * OpenTTD is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * OpenTTD is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with OpenTTD. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/** @file android_bridge.cpp Calls from the game into the Android activity (os/android/project). */

#include "../../stdafx.h"
#include <atomic>
#include "android_bridge.h"

#include <jni.h>
#include <string>
#include <android/log.h>
#include <unwind.h>
#include <dlfcn.h>
#include <SDL3/SDL_system.h>

#include "../../core/geometry_type.hpp"
#include <mutex>
#include <vector>

#include "../../safeguards.h"

/** Collects the return addresses of the stack for #AndroidLogBacktrace. */
struct BacktraceState {
	std::vector<uintptr_t> pcs; ///< Program counters, innermost first.
};

static _Unwind_Reason_Code BacktraceStep(struct _Unwind_Context *context, void *arg)
{
	BacktraceState *state = static_cast<BacktraceState *>(arg);
	uintptr_t pc = _Unwind_GetIP(context);
	if (pc != 0) state->pcs.push_back(pc);
	return state->pcs.size() < 64 ? _URC_NO_REASON : _URC_END_OF_STACK;
}

/**
 * Write a line to the app's own log (tag TouchTTD): Android drops stdout and stderr.
 * @param text The line.
 */
void AndroidLogInfo(const std::string &text)
{
	__android_log_print(ANDROID_LOG_INFO, "TouchTTD", "%s", text.c_str());
}

/**
 * Write the current call stack to the app's log as library and offset ("libmain.so+0x1234"), for a fatal error:
 * Android drops stderr and the crash handler writes nothing there. Turn the offsets into functions with
 * llvm-addr2line and the unstripped libmain.so of the same build.
 */
void AndroidLogBacktrace()
{
	BacktraceState state;
	_Unwind_Backtrace(BacktraceStep, &state);
	for (size_t i = 0; i < state.pcs.size(); i++) {
		Dl_info info{};
		uintptr_t pc = state.pcs[i];
		if (dladdr(reinterpret_cast<void *>(pc), &info) != 0 && info.dli_fname != nullptr) {
			const char *name = strrchr(info.dli_fname, '/');
			__android_log_print(ANDROID_LOG_ERROR, "TouchTTD", "  #%02zu %s+0x%zx", i, name != nullptr ? name + 1 : info.dli_fname, static_cast<size_t>(pc - reinterpret_cast<uintptr_t>(info.dli_fbase)));
		} else {
			__android_log_print(ANDROID_LOG_ERROR, "TouchTTD", "  #%02zu 0x%zx", i, static_cast<size_t>(pc));
		}
	}
}

static std::mutex _top_insets_mutex; ///< Guards the top insets, written by the UI thread.
static int _status_bar_height = 0; ///< Height of the status bar when it is visible, else 0.
static std::vector<Rect> _cutout_rects; ///< The display cutouts, in screen pixels.
static bool _top_insets_reported = false; ///< The activity reported its insets.
static std::atomic<int> _keyboard_height = 0; ///< Height of the soft keyboard, 0 when it's hidden.

/** Called by the activity's surface (OpenTTDSurface.java) when the soft keyboard shows, hides or changes height. */
extern "C" JNIEXPORT void JNICALL Java_io_github_warmmatetea_touchttd_OpenTTDSurface_nativeSetKeyboardHeight(JNIEnv *, jclass, jint height)
{
	_keyboard_height = height;
}

/** @return The height of the soft keyboard in screen pixels, 0 when it's hidden. */
int AndroidGetKeyboardHeight()
{
	return _keyboard_height;
}

/**
 * Called by the activity's surface (OpenTTDSurface.java) when the insets change: the visible status bar and the
 * display cutout's rectangles, for placing the floating chrome at the top of the screen.
 */
extern "C" JNIEXPORT void JNICALL Java_io_github_warmmatetea_touchttd_OpenTTDSurface_nativeSetTopInsets(JNIEnv *env, jclass, jint status_bar, jintArray rects)
{
	std::vector<Rect> cutouts;
	jsize n = env->GetArrayLength(rects);
	std::vector<jint> values(n);
	if (n > 0) env->GetIntArrayRegion(rects, 0, n, values.data());
	for (jsize i = 0; i + 3 < n; i += 4) cutouts.push_back({values[i], values[i + 1], values[i + 2] - 1, values[i + 3] - 1});
	std::lock_guard<std::mutex> lock(_top_insets_mutex);
	_status_bar_height = status_bar;
	_cutout_rects = std::move(cutouts);
	_top_insets_reported = true;
}

/**
 * Where the floating chrome at the top may start, for a horizontal span of the screen.
 * @param left Left edge of the span.
 * @param right Right edge of the span.
 * @param gap Gap to keep from the top edge, a visible status bar and the cutout.
 * @return The top, in screen pixels; -1 when the activity hasn't reported its insets.
 */
int AndroidGetTopChromeY(int left, int right, int gap)
{
	std::lock_guard<std::mutex> lock(_top_insets_mutex);
	if (!_top_insets_reported) return -1;
	int y = std::max(gap, _status_bar_height + (_status_bar_height > 0 ? gap : 0));
	for (const Rect &r : _cutout_rects) {
		if (r.right < left || r.left > right || r.top > y + 200) continue;
		y = std::max(y, r.bottom + 1 + gap);
	}
	return y;
}

/**
 * Tell the activity which system bars to show: the status bar is always hidden, the navigation bar
 * (back, home and recent apps) is shown or hidden. Hidden bars can be swiped in for a moment.
 * @param show_navigation_bar Whether the navigation bar stays on screen.
 * @param light_bars Whether the game is light under the navigation bar (a light skin): dark icons on it.
 */
void AndroidApplySystemBars(bool show_navigation_bar, bool light_bars)
{
	JNIEnv *env = static_cast<JNIEnv *>(SDL_GetAndroidJNIEnv());
	jobject activity = static_cast<jobject>(SDL_GetAndroidActivity());
	__android_log_print(ANDROID_LOG_INFO, "TouchTTD", "AndroidApplySystemBars(%d) env=%p activity=%p", show_navigation_bar, (void *)env, (void *)activity);
	if (env == nullptr || activity == nullptr) return;

	jclass cls = env->GetObjectClass(activity);
	jmethodID method = env->GetMethodID(cls, "applySystemBars", "(ZZ)V");
	if (method != nullptr) {
		env->CallVoidMethod(activity, method, static_cast<jboolean>(show_navigation_bar), static_cast<jboolean>(light_bars));
	} else {
		__android_log_print(ANDROID_LOG_WARN, "TouchTTD", "applySystemBars not found on the activity");
		env->ExceptionClear();
	}
	env->DeleteLocalRef(cls);
	env->DeleteLocalRef(activity);
}

/** A short haptic tick through the activity (Android's performHapticFeedback, round 9 design, 8). */
void AndroidHapticTick()
{
	JNIEnv *env = static_cast<JNIEnv *>(SDL_GetAndroidJNIEnv());
	jobject activity = static_cast<jobject>(SDL_GetAndroidActivity());
	if (env == nullptr || activity == nullptr) return;
	jclass cls = env->GetObjectClass(activity);
	jmethodID method = env->GetMethodID(cls, "hapticTick", "()V");
	if (method != nullptr) {
		env->CallVoidMethod(activity, method);
	} else {
		env->ExceptionClear();
	}
	env->DeleteLocalRef(cls);
	env->DeleteLocalRef(activity);
}

/**
 * Tell the activity whether a game is running. While one is, it keeps a foreground service with a notification, which
 * makes Android much less likely to kill the app in the background.
 * @param running Whether a game is running.
 */
void AndroidSetGameRunning(bool running)
{
	JNIEnv *env = static_cast<JNIEnv *>(SDL_GetAndroidJNIEnv());
	jobject activity = static_cast<jobject>(SDL_GetAndroidActivity());
	__android_log_print(ANDROID_LOG_INFO, "TouchTTD", "AndroidSetGameRunning(%d)", running);
	if (env == nullptr || activity == nullptr) return;

	jclass cls = env->GetObjectClass(activity);
	jmethodID method = env->GetMethodID(cls, "setGameRunning", "(Z)V");
	if (method != nullptr) {
		env->CallVoidMethod(activity, method, static_cast<jboolean>(running));
	} else {
		env->ExceptionClear();
	}
	env->DeleteLocalRef(cls);
	env->DeleteLocalRef(activity);
}

/**
 * Tell the activity which save resumes the game when the app is started afresh (after Android killed it).
 * @param path Full path of the save, or empty to start at the main menu.
 */
void AndroidSetResumeSave(const std::string &path)
{
	JNIEnv *env = static_cast<JNIEnv *>(SDL_GetAndroidJNIEnv());
	jobject activity = static_cast<jobject>(SDL_GetAndroidActivity());
	__android_log_print(ANDROID_LOG_INFO, "TouchTTD", "AndroidSetResumeSave(%s)", path.c_str());
	if (env == nullptr || activity == nullptr) return;

	jclass cls = env->GetObjectClass(activity);
	jmethodID method = env->GetMethodID(cls, "setResumeSave", "(Ljava/lang/String;)V");
	if (method != nullptr) {
		jstring jpath = env->NewStringUTF(path.c_str());
		env->CallVoidMethod(activity, method, jpath);
		env->DeleteLocalRef(jpath);
	} else {
		env->ExceptionClear();
	}
	env->DeleteLocalRef(cls);
	env->DeleteLocalRef(activity);
}
