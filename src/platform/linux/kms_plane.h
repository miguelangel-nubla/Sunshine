/**
 * @file src/platform/linux/kms_plane.h
 * @brief Declarations for tracking the DRM plane captured by KMS capture.
 */
#pragma once

// standard includes
#include <chrono>
#include <optional>
#include <utility>

namespace platf::kms {
  /**
   * @brief Decides when a captured plane that has lost its framebuffer should be picked again.
   *
   * A compositor may move its picture to another plane while a stream is running, or restart.
   * The plane being captured then has no framebuffer, and capturing it again only repeats the
   * last frame. Once it has stayed empty for the given delay, capture should be reinitialized so
   * a plane is chosen again.
   */
  class empty_plane_timer_t {
  public:
    /**
     * @brief Construct a timer.
     *
     * @param delay How long the plane may have no framebuffer before a reinit is due.
     */
    explicit empty_plane_timer_t(std::chrono::steady_clock::duration delay):
        delay_ {delay} {
    }

    /**
     * @brief Record whether the plane has a framebuffer now.
     *
     * @param has_fb True when the plane currently scans out a framebuffer.
     * @param now The current time.
     * @return True once the plane has had no framebuffer for at least the delay.
     */
    bool update(bool has_fb, std::chrono::steady_clock::time_point now) {
      if (has_fb) {
        empty_since_.reset();
        return false;
      }
      if (!empty_since_) {
        empty_since_ = now;
      }
      return now - *empty_since_ >= delay_;
    }

    /**
     * @brief How long the plane has had no framebuffer.
     *
     * @param now The current time.
     * @return The time since the plane lost its framebuffer, or zero when it has one.
     */
    std::chrono::steady_clock::duration empty_for(std::chrono::steady_clock::time_point now) const {
      return empty_since_ ? now - *empty_since_ : std::chrono::steady_clock::duration::zero();
    }

  private:
    std::chrono::steady_clock::duration delay_;  ///< How long an empty plane is tolerated.
    std::optional<std::chrono::steady_clock::time_point> empty_since_;  ///< When the plane lost its framebuffer.
  };

  /**
   * @brief Notices a compositor that answers now and didn't before.
   *
   * Capture can start before the compositor does (a service started at boot), and outlive it
   * while another one takes the screen (a login screen handing over to a session). The
   * compositor says how it turns the screen, so capture starts over to ask the new one.
   */
  class compositor_presence_t {
  public:
    /**
     * @brief Start from what was found when capture started.
     *
     * @param reachable Whether a compositor answered then.
     * @param now The current time.
     * @param interval Time to leave between two looks.
     */
    compositor_presence_t(bool reachable, std::chrono::steady_clock::time_point now, std::chrono::steady_clock::duration interval):
        interval_ {interval},
        next_look_ {now + interval},
        reachable_ {reachable} {
    }

    /**
     * @brief Whether it is time to look for the compositor again.
     *
     * @param now The current time.
     * @return `true` once per interval.
     */
    bool due(std::chrono::steady_clock::time_point now) {
      if (now < next_look_) {
        return false;
      }
      next_look_ = now + interval_;
      return true;
    }

    /**
     * @brief Take in whether a compositor answers now.
     *
     * @param reachable Whether a compositor answers now.
     * @return `true` when one answers that didn't at the last look: capture has to start over.
     */
    bool appeared(bool reachable) {
      const bool before = std::exchange(reachable_, reachable);
      return reachable && !before;
    }

  private:
    std::chrono::steady_clock::duration interval_;  ///< Time between two looks.
    std::chrono::steady_clock::time_point next_look_;  ///< Not before this.
    bool reachable_;  ///< Whether a compositor answered at the last look.
  };
}  // namespace platf::kms
