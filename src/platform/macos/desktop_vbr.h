/**
 * @file src/platform/macos/desktop_vbr.h
 * @brief Native VideoToolbox variable bitrate settings for HEVC desktop streaming.
 */
#pragma once

// standard includes
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <iterator>
#include <optional>

// platform includes
#include <VideoToolbox/VideoToolbox.h>

// local includes
#include "src/vt_vbr_config.h"

namespace platf::vt {
  /**
   * @brief Real-time video budget after audio, transport and error correction reservations.
   */
  struct desktop_vbr_t {
    int target_kbps;  ///< Target for typical moving content.
    int peak_kbps;  ///< VBV refill rate, not an instantaneous network limit.

    double buffer_seconds;  ///< Size of the real-time VBV window.
    double stream_fps;  ///< Negotiated display cadence, including fractional refresh rates.

    /**
     * @brief Interpolate video budgets by pixel area for landscape, portrait and custom streams.
     * @param codec Negotiated codec.
     * @param width Stream width in pixels.
     * @param height Stream height in pixels.
     * @param fps Stream frames per second.
     * @param budget Video budget in kbps after protocol overhead and server limits.
     * @param options User settings at the 1440p60 reference point.
     * @return Native HEVC VBR parameters, or no value for standard rate control.
     */
    static std::optional<desktop_vbr_t> select(CMVideoCodecType codec, int width, int height, double fps, int budget, const config::vt_vbr_config_t &options) {
      if (!options.enabled || codec != kCMVideoCodecType_HEVC || width <= 0 || height <= 0 || !std::isfinite(fps) || fps <= 0 || budget <= 0) {
        return std::nullopt;
      }
      const double area = options.auto_resolution ? static_cast<double>(width) * height : 2560.0 * 1440;

      struct point_t {
        double pixels;  ///< Frame area.
        double target;  ///< Typical rate in kbps.
        double peak;  ///< VBV rate in kbps.
      };

      constexpr point_t curve[] = {
        {0, 0, 0},
        {1280 * 720, 2000, 4000},
        {1920 * 1080, 4000, 6000},
        {2772 * 1280, 6800, 9600},
        {2560 * 1440, 7000, 10000},
        {3840 * 2160, 15000, 22000},
      };
      const auto *hi = curve + 1;
      while (hi < std::end(curve) - 1 && area > hi->pixels) {
        ++hi;
      }
      const auto *lo = hi - 1;
      const double fraction = (area - lo->pixels) / (hi->pixels - lo->pixels);
      const double quality = options.quality == "saver" ? 0.75 : options.quality == "quality" ? 1.3 :
                                                                                                1.0;
      const double scale = quality * (options.auto_fps ? std::sqrt(fps / 60.0) : 1.0);
      const double target = std::lerp(lo->target, hi->target, fraction) * options.target / 7000.0 * scale;
      const double peak = std::lerp(lo->peak, hi->peak, fraction) * options.peak / 10000.0 * scale;
      const int capped = std::min(budget, static_cast<int>(std::round(std::clamp(peak, 100.0, 500000.0))));
      const double scaled_target = std::clamp(target / peak, 0.0, 1.0) * capped;
      return desktop_vbr_t {std::clamp(static_cast<int>(std::round(scaled_target)), 1, capped), capped, options.buffer, fps};
    }

    /**
     * @brief Apply mutually compatible VBR properties to a fresh session before encoding.
     * @param session Hardware HEVC compression session.
     * @param timescale Encoder time units per second, one unit per frame.
     * @return First failing property status, or noErr.
     */
#if __MAC_OS_X_VERSION_MAX_ALLOWED >= 260000
    OSStatus apply(VTCompressionSessionRef session, int timescale) const API_AVAILABLE(macos(26.0)) {
      // The Apple silicon encoder runs its timeline at double speed. Scale bit budgets
      // and express the configured real-time buffer in units of session time.
      const double multiplier = timescale / stream_fps;
      const auto scaled = [multiplier](int kbps) {
        return static_cast<std::int32_t>(std::round(kbps * 1000.0 * multiplier));
      };
      const auto set = [session](CFStringRef key, CFNumberType type, const void *value) {
        CFNumberRef number = CFNumberCreate(kCFAllocatorDefault, type, value);
        const auto status = VTSessionSetProperty(session, key, number);
        CFRelease(number);
        return status;
      };
      const auto target = scaled(target_kbps);
      const auto peak = scaled(peak_kbps);
      const float duration = static_cast<float>(buffer_seconds / multiplier);
      if (auto status = set(kVTCompressionPropertyKey_VariableBitRate, kCFNumberSInt32Type, &target)) {
        return status;
      }
      if (auto status = set(kVTCompressionPropertyKey_VBVMaxBitRate, kCFNumberSInt32Type, &peak)) {
        return status;
      }
      return set(kVTCompressionPropertyKey_VBVBufferDuration, kCFNumberFloat32Type, &duration);
    }
#endif
  };
}  // namespace platf::vt
