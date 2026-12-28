/**
 * @file src/vt_vbr_config.h
 * @brief User-configurable reference rates for VideoToolbox HEVC streaming.
 */
#pragma once

// standard includes
#include <string>

namespace config {
  /**
   * @brief Reference rates describe a 2560x1440 stream at 60 frames per second.
   */
  struct vt_vbr_config_t {
    bool enabled = true;  ///< Use native VBR if the encoder accepts it.
    bool auto_resolution = true;  ///< Scale with negotiated pixel count.
    bool auto_fps = true;  ///< Scale with the square root of the frame-rate ratio.
    int target = 7000;  ///< Reference target in kbps.
    int peak = 10000;  ///< Reference VBV refill rate in kbps.
    double buffer = 0.5;  ///< Real-time VBV buffer duration in seconds.
    std::string quality = "balanced";  ///< Data saver, balanced or high quality.
  };
}  // namespace config
