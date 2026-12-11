/*
 * Copyright 2025 Toni500git
 *
 * Redistribution and use in source and binary forms, with or without modification, are permitted provided that the
 * following conditions are met:
 *
 * 1. Redistributions of source code must retain the above copyright notice, this list of conditions and the following
 * disclaimer.
 *
 * 2. Redistributions in binary form must reproduce the above copyright notice, this list of conditions and the
 * following disclaimer in the documentation and/or other materials provided with the distribution.
 *
 * 3. Neither the name of the copyright holder nor the names of its contributors may be used to endorse or promote
 * products derived from this software without specific prior written permission.
 *
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS “AS IS” AND ANY EXPRESS OR IMPLIED WARRANTIES,
 * INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE
 * DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL,
 * SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR
 * SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY,
 * WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
 * OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 *
 */

#ifndef _GUI_HPP_
#define _GUI_HPP_

// The GTK3 window of customfetch-gui

#if GUI_APP

#  include <gdkmm/pixbuf.h>
#  include <gdkmm/pixbufanimation.h>
#  include <gtkmm/alignment.h>
#  include <gtkmm/box.h>
#  include <gtkmm/container.h>
#  include <gtkmm/image.h>
#  include <gtkmm/label.h>
#  include <gtkmm/overlay.h>
#  include <gtkmm/window.h>

#  include "config.hpp"
#  include "libcufetch/parse.hh"
#  include "util/paths.hpp"

namespace gui
{

// The logo (ASCII art or image) and the layout side by side, over an optional background image
class Window : public Gtk::Window
{
public:
    /**
     * Initialize and create everything and parse layout with source path.
     * @param config The config class
     * @param path The logo source path
     * @param module_map The modules the tags can query
     **/
    Window(const Config& config, const fs::path& path, const module_map_t& module_map);
    // Destroy the window, handled by GTK
    virtual ~Window();

private:
    const Config&       m_config;
    const fs::path&     m_path;
    const module_map_t& m_module_map;

    // The logo is an image, drawn by m_img, instead of ASCII art in m_label
    bool m_is_image;

    // m_bg_image under the rest
    Gtk::Overlay m_overlay;

    // The logo image and m_label, side by side
    Gtk::Box m_box;

    // Centers m_box
    Gtk::Alignment m_alignment;

    // The rendered ASCII art and layout, as Pango markup
    Gtk::Label m_label;

    // The logo image, owned by GTK (Gtk::manage)
    Gtk::Image* m_img;

    // gui.bg-image, scaled to the window
    Gtk::Image m_bg_image;

    // The current frame of an animated background
    Glib::RefPtr<Gdk::PixbufAnimationIter> m_iter;

    Glib::RefPtr<Gdk::PixbufAnimation> m_bg_animation;
    Glib::RefPtr<Gdk::Pixbuf>          m_bg_static_image;
    int                                m_width, m_height;

    // Render the logo and layout again into m_label. Returns true so the --loop-ms timer keeps running
    bool SetLayoutMarkup();

    // Update background image size (gif or static)
    // on window resize
    void OnWindowResize(const Gtk::Allocation& allocation)
    {
        m_width  = allocation.get_width();
        m_height = allocation.get_height();

        if (m_bg_static_image)
            // static image: update to fit the new window size
            UpdateStaticImage();
        else if (m_iter)
            // gif: update the current frame
            UpdateFrame();
    }

    // Update background gif size
    bool OnUpdateAnimation()
    {
        if (!m_iter)
            m_iter = m_bg_animation->get_iter(nullptr);
        else
            m_iter->advance();

        UpdateFrame();
        return true;  // continue the timer
    }

    // Update background image size
    void UpdateStaticImage()
    {
        // scale the static image to fit the window size
        const Glib::RefPtr<Gdk::Pixbuf> scaled_image =
            m_bg_static_image->scale_simple(m_width, m_height, Gdk::INTERP_BILINEAR);
        m_bg_image.set(scaled_image);
    }

    // Update background gif size in the current frame
    void UpdateFrame()
    {
        // scale the current frame of the animation to fit the window size
        const Glib::RefPtr<Gdk::Pixbuf> current_frame = m_iter->get_pixbuf();
        if (current_frame)
        {
            const Glib::RefPtr<Gdk::Pixbuf> scaled_frame =
                current_frame->scale_simple(m_width, m_height, Gdk::INTERP_BILINEAR);
            m_bg_image.set(scaled_frame);
        }
    }
};

}  // namespace gui

#endif  // GUI_APP

#endif  // _GUI_HPP_
