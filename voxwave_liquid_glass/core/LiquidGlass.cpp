#include "Shaders.h"

namespace voxwave
{
using namespace juce::gl;

namespace
{
    std::vector<LiquidGlass*>& hosts()
    {
        static std::vector<LiquidGlass*> list;
        return list;
    }

    std::vector<GlassSurface*>& surfaces()
    {
        static std::vector<GlassSurface*> list;
        return list;
    }

    bool sameRect (juce::Rectangle<float> a, juce::Rectangle<float> b)
    {
        return std::abs (a.getX() - b.getX()) < 0.01f && std::abs (a.getY() - b.getY()) < 0.01f
            && std::abs (a.getWidth() - b.getWidth()) < 0.01f && std::abs (a.getHeight() - b.getHeight()) < 0.01f;
    }

    bool sameStyle (const GlassStyle& a, const GlassStyle& b)
    {
        return std::memcmp (&a, &b, sizeof (GlassStyle)) == 0;
    }

    bool sameState (const GlassState& a, const GlassState& b)
    {
        return std::abs (a.hover - b.hover) < 0.001f && std::abs (a.pressed - b.pressed) < 0.001f
            && std::abs (a.active - b.active) < 0.001f && std::abs (a.alpha - b.alpha) < 0.001f;
    }
}

bool LiquidGlass::Item::operator== (const Item& o) const noexcept
{
    return sameRect (logical, o.logical) && sameStyle (style, o.style) && sameState (state, o.state);
}

//==============================================================================
struct LiquidGlass::GL
{
    std::unique_ptr<juce::OpenGLShaderProgram> background, copy, glass;
    juce::OpenGLFrameBuffer backgroundFbo, panelFbo;
    GLuint vbo = 0;
    int width = 0, height = 0;

    struct GlassUniforms
    {
        GLint source, viewport, quad, rect, radius, bevel, refract, chroma, frost, specular, fresnel,
              rainbow, shininess, shadow, shadowRadius, shadowOffset, scale, alpha, dark, tint, rim;
    } u {};

    double frameTimes[16] {};
    int frameIndex = 0;

    static std::unique_ptr<juce::OpenGLShaderProgram> build (juce::OpenGLContext& c, const char* fragment)
    {
        auto p = std::make_unique<juce::OpenGLShaderProgram> (c);
        if (p->addVertexShader (juce::OpenGLHelpers::translateVertexShaderToV3 (shaders::quadVertex))
            && p->addFragmentShader (juce::OpenGLHelpers::translateFragmentShaderToV3 (fragment))
            && p->link())
            return p;

        DBG ("Liquid Glass shader error: " << p->getLastError());
        return nullptr;
    }

    static GLint loc (juce::OpenGLShaderProgram& p, const char* name)
    {
        return glGetUniformLocation (p.getProgramID(), name);
    }

    void drawQuad (juce::OpenGLShaderProgram& p, float x, float y, float w, float h)
    {
        glUniform4f (loc (p, "uQuad"), x, y, w, h);
        const auto pos = (GLuint) glGetAttribLocation (p.getProgramID(), "position");
        glBindBuffer (GL_ARRAY_BUFFER, vbo);
        glEnableVertexAttribArray (pos);
        glVertexAttribPointer (pos, 2, GL_FLOAT, GL_FALSE, 0, nullptr);
        glDrawArrays (GL_TRIANGLE_STRIP, 0, 4);
        glDisableVertexAttribArray (pos);
    }

    void fullScreen (juce::OpenGLShaderProgram& p)
    {
        drawQuad (p, 0.0f, 0.0f, (float) width, (float) height);
    }
};

//==============================================================================
LiquidGlass::LiquidGlass()
{
    hosts().push_back (this);
}

LiquidGlass::~LiquidGlass()
{
    detach();
    hosts().erase (std::remove (hosts().begin(), hosts().end(), this), hosts().end());
}

void LiquidGlass::attachTo (juce::Component& r)
{
    detach();
    root = &r;
    if (VoxWaveLookAndFeel::shaderGlass)
    {
        context.setRenderer (this);
        context.setComponentPaintingEnabled (true);
        context.setContinuousRepainting (false);
       #if JUCE_MAC
        context.setOpenGLVersionRequired (juce::OpenGLContext::openGL3_2);
       #endif
        context.attachTo (r);
    }
    startTimerHz (30);
    rebuild (true);

    // Test hook: VOXWAVE_GLASS_CAPTURE=/path/file.png writes one composited
    // frame (glass layer + painted components) shortly after the editor opens.
    const auto capturePath = juce::SystemStats::getEnvironmentVariable ("VOXWAVE_GLASS_CAPTURE", {});
    if (capturePath.isNotEmpty())
    {
        juce::Component::SafePointer<juce::Component> safeRoot (root);

        auto write = [safeRoot, capturePath] (juce::Image glLayer)
        {
            if (safeRoot == nullptr)
                return;
            auto* c = safeRoot.getComponent();
            const float scale = glLayer.isValid() ? (float) glLayer.getWidth() / (float) c->getWidth() : 2.0f;
            auto components = c->createComponentSnapshot (c->getLocalBounds(), true, scale);
            juce::Image out (juce::Image::ARGB, components.getWidth(), components.getHeight(), true);
            {
                juce::Graphics g (out);
                if (glLayer.isValid())
                    g.drawImage (glLayer, out.getBounds().toFloat());
                g.drawImageAt (components, 0, 0);
            }
            const juce::File file (capturePath);
            file.deleteFile();
            juce::FileOutputStream stream (file);
            juce::PNGImageFormat().writeImageToStream (out, stream);
            DBG ("VoxWave Liquid Glass capture: " << file.getFullPathName());
        };

        // Waits (up to ~6 s) until the GL pipeline is running, then grabs a frame.
        auto attempt = std::make_shared<std::function<void (int)>>();
        *attempt = [this, safeRoot, write, weak = std::weak_ptr<std::function<void (int)>> (attempt)] (int triesLeft)
        {
            const auto& all = hosts();
            if (safeRoot == nullptr || std::find (all.begin(), all.end(), this) == all.end() || root != safeRoot.getComponent())
                return;

            if (isRendering())
            {
                captureNextFrame (write);
                safeRoot->repaint();
            }
            else if (triesLeft > 0 && VoxWaveLookAndFeel::shaderGlass)
            {
                if (auto next = weak.lock())
                    juce::Timer::callAfterDelay (250, [next, triesLeft] { (*next) (triesLeft - 1); });
            }
            else
            {
                write ({});
            }
        };
        juce::Timer::callAfterDelay (1000, [attempt] { (*attempt) (20); });
    }
}

void LiquidGlass::detach()
{
    stopTimer();
    cancelPendingUpdate();
    if (root != nullptr && context.isAttached())
        context.detach();
    root = nullptr;
    rendering = false;
}

LiquidGlass* LiquidGlass::findFor (const juce::Component& c)
{
    for (auto* h : hosts())
        if (h->root != nullptr && (h->root == &c || h->root->isParentOf (&c)))
            return h;
    return nullptr;
}

void LiquidGlass::surfacesChanged()
{
    for (auto* h : hosts())
        h->triggerAsyncUpdate();
}

void LiquidGlass::requestRepaint()
{
    if (root == nullptr)
        return;
    if (VoxWaveLookAndFeel::shaderGlass)
        context.triggerRepaint();
    else
        root->repaint();
}

void LiquidGlass::setTheme (const VoxWaveTheme& t, float amount)
{
    {
        const juce::SpinLock::ScopedLockType sl (lock);
        theme = t;
        glassAmount = juce::jlimit (0.0f, 1.0f, amount);
        backgroundDirty = panelsDirty = true;
    }
    requestRepaint();
}

void LiquidGlass::setBackgroundGrid (float opacity)
{
    {
        const juce::SpinLock::ScopedLockType sl (lock);
        grid = opacity;
        backgroundDirty = panelsDirty = true;
    }
    requestRepaint();
}

void LiquidGlass::captureNextFrame (std::function<void (juce::Image)> callback)
{
    {
        const juce::SpinLock::ScopedLockType sl (lock);
        capture = std::move (callback);
    }
    requestRepaint();
}

//==============================================================================
std::vector<LiquidGlass::Item> LiquidGlass::collectItems() const
{
    std::vector<Item> list;
    if (root == nullptr)
        return list;

    for (auto* s : surfaces())
    {
        auto& owner = s->getOwner();
        if (! s->isEnabled() || ! (root == &owner || root->isParentOf (&owner)) || ! owner.isShowing())
            continue;
        const auto area = root->getLocalArea (&owner, s->getArea());
        if (area.isEmpty())
            continue;
        list.push_back ({ area, s->getStyle(), s->getState() });
    }

    std::stable_sort (list.begin(), list.end(), [] (const Item& a, const Item& b) { return a.style.layer < b.style.layer; });
    return list;
}

void LiquidGlass::rebuild (bool force)
{
    auto now = collectItems();
    if (! force && now.size() == shownItems.size() && std::equal (now.begin(), now.end(), shownItems.begin()))
        return;

    bool panelsChanged = now.size() != shownItems.size();
    for (size_t i = 0; ! panelsChanged && i < now.size(); ++i)
        if (now[i].style.layer == GlassStyle::panelLayer || shownItems[i].style.layer == GlassStyle::panelLayer)
            panelsChanged = ! (now[i] == shownItems[i]);

    shownItems = now;
    {
        const juce::SpinLock::ScopedLockType sl (lock);
        items = std::move (now);
        panelsDirty = panelsDirty || panelsChanged;
    }
    requestRepaint();
}

//==============================================================================
void LiquidGlass::newOpenGLContextCreated()
{
    gl = std::make_unique<GL>();
    gl->background = GL::build (context, shaders::background);
    gl->copy = GL::build (context, shaders::copy);
    gl->glass = GL::build (context, shaders::glass);

    if (gl->background == nullptr || gl->copy == nullptr || gl->glass == nullptr)
    {
        gl.reset();
        rendering = false;
        juce::MessageManager::callAsync ([this] { if (root != nullptr) root->repaint(); });
        return;
    }

    const GLfloat quad[] = { 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 1.0f, 1.0f, 1.0f };
    glGenBuffers (1, &gl->vbo);
    glBindBuffer (GL_ARRAY_BUFFER, gl->vbo);
    glBufferData (GL_ARRAY_BUFFER, sizeof (quad), quad, GL_STATIC_DRAW);

    auto& p = *gl->glass;
    auto& u = gl->u;
    u.source = GL::loc (p, "uSource");          u.viewport = GL::loc (p, "uViewport");
    u.quad = GL::loc (p, "uQuad");              u.rect = GL::loc (p, "uRect");
    u.radius = GL::loc (p, "uRadius");          u.bevel = GL::loc (p, "uBevel");
    u.refract = GL::loc (p, "uRefract");        u.chroma = GL::loc (p, "uChroma");
    u.frost = GL::loc (p, "uFrost");            u.specular = GL::loc (p, "uSpecular");
    u.shininess = GL::loc (p, "uShininess");
    u.fresnel = GL::loc (p, "uFresnel");        u.rainbow = GL::loc (p, "uRainbow");
    u.shadow = GL::loc (p, "uShadow");          u.shadowRadius = GL::loc (p, "uShadowRadius");
    u.shadowOffset = GL::loc (p, "uShadowOffset");
    u.scale = GL::loc (p, "uScale");            u.alpha = GL::loc (p, "uAlpha");
    u.dark = GL::loc (p, "uDark");              u.tint = GL::loc (p, "uTint");
    u.rim = GL::loc (p, "uRim");

    // Warm-up: some drivers (Intel on macOS) compile the final shader variant lazily on
    // the first draw. renderOpenGL() runs while JUCE holds the message-thread lock, and
    // such a compile can then stall the whole UI. Draw every program once here, into an
    // offscreen target and into the window framebuffer, with and without blending.
    {
        juce::OpenGLFrameBuffer source, target;
        if (source.initialise (context, 8, 8) && target.initialise (context, 8, 8))
        {
            auto drawAll = [this, &source] (int w, int h)
            {
                glViewport (0, 0, w, h);
                glActiveTexture (GL_TEXTURE0);
                glBindTexture (GL_TEXTURE_2D, source.getTextureID());
                for (int blend = 0; blend < 2; ++blend)
                {
                    if (blend == 0) glDisable (GL_BLEND);
                    else { glEnable (GL_BLEND); glBlendFunc (GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA); }

                    for (auto* program : { gl->background.get(), gl->copy.get(), gl->glass.get() })
                    {
                        program->use();
                        glUniform1i (GL::loc (*program, "uSource"), 0);
                        glUniform2f (GL::loc (*program, "uViewport"), (float) w, (float) h);
                        gl->drawQuad (*program, 0.0f, 0.0f, (float) w, (float) h);
                    }
                }
                glDisable (GL_BLEND);
            };

            target.makeCurrentRenderingTarget();
            drawAll (8, 8);
            target.releaseAsRenderingTarget();

            drawAll (1, 1);   // window framebuffer; overwritten by the first real frame

            // JUCE's component-image copy (OpenGLContext::copyTexture) has its own program,
            // which would otherwise be compiled on the first frame under the message lock.
            glActiveTexture (GL_TEXTURE0);
            glBindTexture (GL_TEXTURE_2D, source.getTextureID());
            for (const bool blend : { false, true })
                context.copyTexture ({ 0, 0, 1, 1 }, { 0, 0, 8, 8 }, 1, 1, false, blend);
            glBindTexture (GL_TEXTURE_2D, 0);
            glFinish();
        }
    }

    {
        const juce::SpinLock::ScopedLockType sl (lock);
        backgroundDirty = panelsDirty = true;
    }
    rendering = true;
    juce::MessageManager::callAsync ([this] { if (root != nullptr) root->repaint(); });
}

void LiquidGlass::openGLContextClosing()
{
    rendering = false;
    if (gl != nullptr)
    {
        if (gl->vbo != 0)
            glDeleteBuffers (1, &gl->vbo);
        gl->backgroundFbo.release();
        gl->panelFbo.release();
    }
    gl.reset();
}

void LiquidGlass::renderOpenGL()
{
    if (gl == nullptr || root == nullptr)
    {
        juce::OpenGLHelpers::clear (juce::Colours::transparentBlack);
        return;
    }

    const auto start = juce::Time::getMillisecondCounterHiRes();
    const float scale = (float) context.getRenderingScale();

    std::vector<Item> list;
    VoxWaveTheme t;
    float amount, gridAmount;
    bool bgDirty, panDirty;
    std::function<void (juce::Image)> captureCallback;
    {
        const juce::SpinLock::ScopedLockType sl (lock);
        list = items;
        t = theme;
        amount = glassAmount;
        gridAmount = grid;
        bgDirty = backgroundDirty;
        panDirty = panelsDirty;
        backgroundDirty = panelsDirty = false;
        std::swap (captureCallback, capture);
    }

    const auto* target = context.getTargetComponent();
    if (target == nullptr)
        return;
    const int W = juce::jmax (1, juce::roundToInt ((float) target->getWidth() * scale));
    const int H = juce::jmax (1, juce::roundToInt ((float) target->getHeight() * scale));

    GLint screenFbo = 0;
    glGetIntegerv (GL_FRAMEBUFFER_BINDING, &screenFbo);

    if (W != gl->width || H != gl->height || ! gl->backgroundFbo.isValid() || ! gl->panelFbo.isValid())
    {
        gl->width = W;
        gl->height = H;
        gl->backgroundFbo.initialise (context, W, H);
        gl->panelFbo.initialise (context, W, H);
        bgDirty = panDirty = true;
    }

    glDisable (GL_DEPTH_TEST);
    glDisable (GL_SCISSOR_TEST);
    glDisable (GL_CULL_FACE);

    auto rgb = [] (juce::Colour c) { return juce::Vector3D<float> (c.getFloatRed(), c.getFloatGreen(), c.getFloatBlue()); };
    const bool dark = t.isDark;

    static const bool profile = juce::SystemStats::getEnvironmentVariable ("VOXWAVE_GLASS_PROFILE", {}).isNotEmpty();
    double tPrev = juce::Time::getMillisecondCounterHiRes();
    juce::String profileLine;
    auto mark = [&] (const char* what)
    {
        if (! profile) return;
        glFinish();
        const auto now = juce::Time::getMillisecondCounterHiRes();
        profileLine << what << " " << juce::String (now - tPrev, 2) << "  ";
        tPrev = now;
    };
    mark ("setup");

    // 1. Background
    if (bgDirty)
    {
        gl->backgroundFbo.makeCurrentRenderingTarget();
        glViewport (0, 0, W, H);
        glDisable (GL_BLEND);
        auto& p = *gl->background;
        p.use();
        const auto top = rgb (t.backgroundTop), bottom = rgb (t.backgroundBottom), accent = rgb (t.accent);
        const auto second = rgb (dark ? juce::Colour (0xff5b5bd6) : juce::Colour (0xff7aa7ff));
        glUniform2f (GL::loc (p, "uViewport"), (float) W, (float) H);
        glUniform3f (GL::loc (p, "uTop"), top.x, top.y, top.z);
        glUniform3f (GL::loc (p, "uBottom"), bottom.x, bottom.y, bottom.z);
        glUniform3f (GL::loc (p, "uAccent"), accent.x, accent.y, accent.z);
        glUniform3f (GL::loc (p, "uSecond"), second.x, second.y, second.z);
        glUniform1f (GL::loc (p, "uScale"), scale);
        glUniform1f (GL::loc (p, "uDark"), dark ? 1.0f : 0.0f);
        glUniform1f (GL::loc (p, "uGrid"), gridAmount);
        gl->fullScreen (p);
        gl->backgroundFbo.releaseAsRenderingTarget();
    }

    // Glass element: one quad (element + shadow margin) through the glass shader
    auto drawItem = [&] (const Item& it, GLuint sourceTexture)
    {
        auto& p = *gl->glass;
        const auto& s = it.style;
        const auto& st = it.state;
        auto r = it.logical * scale;
        r.setY ((float) H - r.getBottom());   // OpenGL: y up

        float radius = s.cornerRadius * scale;
        if (s.shape == GlassStyle::Shape::circle)
        {
            const float d = juce::jmin (r.getWidth(), r.getHeight());
            r = r.withSizeKeepingCentre (d, d);
            radius = d * 0.5f;
        }
        else if (s.shape == GlassStyle::Shape::capsule)
        {
            radius = juce::jmin (r.getWidth(), r.getHeight()) * 0.5f;
        }
        radius = juce::jmin (radius, juce::jmin (r.getWidth(), r.getHeight()) * 0.5f);

        const float k = 0.5f + amount;
        const float refract = s.refraction * k * (1.0f - 0.45f * st.pressed) * scale;
        const float specular = s.specular * (0.7f + 0.6f * amount) * (1.0f + 0.4f * st.hover - 0.3f * st.pressed);
        const float tintAmount = juce::jlimit (0.0f, 1.0f, s.tint * (1.8f - 1.4f * amount) * (dark ? 1.0f : 1.35f));
        const auto tintColour = t.glassTint.interpolatedWith (t.accent, st.active);
        const float tintAlpha = tintAmount * (1.0f - st.active) + 0.62f * st.active;
        const float rimAlpha = juce::jlimit (0.0f, 1.0f, s.rimGlow + 0.22f * st.active + 0.08f * st.hover);
        const float margin = (s.shadowRadius * 2.5f + s.shadowOffset) * scale;

        glUniform1i (gl->u.source, 0);
        glActiveTexture (GL_TEXTURE0);
        glBindTexture (GL_TEXTURE_2D, sourceTexture);
        glUniform2f (gl->u.viewport, (float) W, (float) H);
        glUniform4f (gl->u.rect, r.getX(), r.getY(), r.getWidth(), r.getHeight());
        glUniform1f (gl->u.radius, radius);
        glUniform1f (gl->u.bevel, s.bevel * scale);
        glUniform1f (gl->u.refract, refract);
        glUniform1f (gl->u.chroma, s.chromatic * k);
        glUniform1f (gl->u.frost, s.frost * (1.6f - amount) * scale);
        glUniform1f (gl->u.specular, specular);
        glUniform1f (gl->u.shininess, s.shininess);
        glUniform1f (gl->u.fresnel, s.fresnel);
        glUniform1f (gl->u.rainbow, s.rainbow * k);
        glUniform1f (gl->u.shadow, s.shadow * (dark ? 1.0f : 0.6f));
        glUniform1f (gl->u.shadowRadius, s.shadowRadius * scale);
        glUniform1f (gl->u.shadowOffset, s.shadowOffset * scale);
        glUniform1f (gl->u.scale, scale);
        glUniform1f (gl->u.alpha, st.alpha);
        glUniform1f (gl->u.dark, dark ? 1.0f : 0.0f);
        glUniform4f (gl->u.tint, tintColour.getFloatRed(), tintColour.getFloatGreen(), tintColour.getFloatBlue(), tintAlpha);
        glUniform4f (gl->u.rim, t.accent.getFloatRed(), t.accent.getFloatGreen(), t.accent.getFloatBlue(), rimAlpha);

        gl->drawQuad (p, r.getX() - margin, r.getY() - margin, r.getWidth() + 2.0f * margin, r.getHeight() + 2.0f * margin);
    };

    mark (bgDirty ? "background" : "-");

    // 2. Panel layer: background + panels (re-rendered only when panels changed)
    if (panDirty)
    {
        gl->panelFbo.makeCurrentRenderingTarget();
        glViewport (0, 0, W, H);
        glDisable (GL_BLEND);
        gl->copy->use();
        glUniform1i (GL::loc (*gl->copy, "uSource"), 0);
        glUniform2f (GL::loc (*gl->copy, "uViewport"), (float) W, (float) H);
        glActiveTexture (GL_TEXTURE0);
        glBindTexture (GL_TEXTURE_2D, gl->backgroundFbo.getTextureID());
        gl->fullScreen (*gl->copy);

        glEnable (GL_BLEND);
        glBlendFunc (GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        gl->glass->use();
        for (const auto& it : list)
            if (it.style.layer == GlassStyle::panelLayer)
                drawItem (it, gl->backgroundFbo.getTextureID());
        gl->panelFbo.releaseAsRenderingTarget();
    }

    mark (panDirty ? "panels" : "-");

    // 3. Screen: panel layer + controls
    glBindFramebuffer (GL_FRAMEBUFFER, (GLuint) screenFbo);
    glViewport (0, 0, W, H);
    glDisable (GL_BLEND);
    gl->copy->use();
    glUniform1i (GL::loc (*gl->copy, "uSource"), 0);
    glUniform2f (GL::loc (*gl->copy, "uViewport"), (float) W, (float) H);
    glActiveTexture (GL_TEXTURE0);
    glBindTexture (GL_TEXTURE_2D, gl->panelFbo.getTextureID());
    gl->fullScreen (*gl->copy);

    glEnable (GL_BLEND);
    glBlendFunc (GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    gl->glass->use();
    for (const auto& it : list)
        if (it.style.layer != GlassStyle::panelLayer)
            drawItem (it, gl->panelFbo.getTextureID());

    mark ("controls");
    if (profile)
        std::printf ("glass %dx%d items %d: %s\n", W, H, (int) list.size(), profileLine.toRawUTF8());

    if (captureCallback)
    {
        juce::Image image (juce::Image::ARGB, W, H, true);
        {
            juce::HeapBlock<juce::uint8> pixels ((size_t) W * (size_t) H * 4);
            glPixelStorei (GL_PACK_ALIGNMENT, 1);
            glReadPixels (0, 0, W, H, GL_RGBA, GL_UNSIGNED_BYTE, pixels.get());
            const juce::Image::BitmapData bd (image, juce::Image::BitmapData::writeOnly);
            for (int y = 0; y < H; ++y)
            {
                const auto* row = pixels.get() + (size_t) (H - 1 - y) * (size_t) W * 4;
                for (int x = 0; x < W; ++x)
                    bd.setPixelColour (x, y, juce::Colour (row[x * 4], row[x * 4 + 1], row[x * 4 + 2], (juce::uint8) 255));
            }
        }
        juce::MessageManager::callAsync ([cb = std::move (captureCallback), image] { cb (image); });
    }

    // Leave a clean state for JUCE's component compositing
    glDisable (GL_BLEND);
    glBindTexture (GL_TEXTURE_2D, 0);
    glBindBuffer (GL_ARRAY_BUFFER, 0);
    glUseProgram (0);

    if (captureCallback)
        return;   // the read-back isn't part of normal rendering
    auto& times = gl->frameTimes;
    times[gl->frameIndex++ % 16] = juce::Time::getMillisecondCounterHiRes() - start;
    double sum = 0;
    for (auto v : times) sum += v;
    frameMs = sum / 16.0;
}

//==============================================================================
namespace
{
    /** Classic look: true if the LookAndFeel draws this surface's body itself
        (buttons and dropdowns, and the slider inside knobs and faders). */
    bool bodyDrawnByLookAndFeel (const juce::Component& owner)
    {
        if (owner.getProperties().contains ("vwGlass"))
            return true;
        for (auto* child : owner.getChildren())
            if (child->getProperties().contains ("vwGlass"))
                return true;
        return false;
    }
}

void LiquidGlass::paintClassic (juce::Graphics& g, const VoxWaveTheme& t)
{
    using namespace juce;
    const auto bounds = root->getLocalBounds().toFloat();
    g.setGradientFill (ColourGradient (t.backgroundTop, 0.0f, 0.0f, t.backgroundBottom, bounds.getWidth(), bounds.getHeight(), false));
    g.fillAll();

    {
        const auto frame = bounds.reduced (1.0f);
        g.setColour (t.panelBorder);
        g.drawRoundedRectangle (frame.reduced (0.5f), 16.0f, 1.0f);

        ColourGradient edge (t.glassHighlight.withAlpha (0.0f), frame.getX() + 16.0f, 0.0f,
                             t.glassHighlight.withAlpha (0.0f), frame.getRight() - 16.0f, 0.0f, false);
        edge.addColour (0.5, t.glassHighlight.withMultipliedAlpha (0.6f));
        g.setGradientFill (edge);
        g.fillRect (Rectangle<float> (frame.getX() + 16.0f, frame.getY() + 1.0f, frame.getWidth() - 32.0f, 1.0f));
    }

    struct Body { Rectangle<float> area; const GlassSurface* surface; };
    std::vector<Body> bodies;
    for (auto* s : surfaces())
    {
        auto& owner = s->getOwner();
        if (! s->isEnabled() || ! (root == &owner || root->isParentOf (&owner)) || ! owner.isShowing())
            continue;
        const auto area = root->getLocalArea (&owner, s->getArea());
        if (! area.isEmpty())
            bodies.push_back ({ area, s });
    }

    // Panels first: all shadows, then the panels on top of them
    for (const auto& b : bodies)
        if (b.surface->getStyle().layer == GlassStyle::panelLayer)
            VoxWaveLookAndFeel::drawPanelShadow (g, t, b.area, b.surface->getStyle().cornerRadius);
    for (const auto& b : bodies)
        if (b.surface->getStyle().layer == GlassStyle::panelLayer)
            VoxWaveLookAndFeel::drawGlassPanel (g, t, b.area, b.surface->getState().hover, b.surface->getStyle().cornerRadius);

    for (const auto& b : bodies)
    {
        const auto& style = b.surface->getStyle();
        const auto& state = b.surface->getState();
        if (style.layer == GlassStyle::panelLayer)
            continue;

        auto r = b.area;
        if (style.shape == GlassStyle::Shape::circle)
        {
            // Knob bodies come from the LookAndFeel, the shadow under them from here
            const float d = jmin (r.getWidth(), r.getHeight());
            Path body;
            body.addEllipse (r.withSizeKeepingCentre (d, d));
            VoxWaveLookAndFeel::drawShadowOutside (g, body, DropShadow (t.shadow.withMultipliedAlpha (1.2f),
                                                                        roundToInt (t.shadowRadius * 1.4f), { 0, 3 }));
            continue;
        }
        if (bodyDrawnByLookAndFeel (b.surface->getOwner()))
            continue;

        const float radius = style.shape == GlassStyle::Shape::capsule ? jmin (r.getWidth(), r.getHeight()) * 0.5f
                                                                       : style.cornerRadius;
        if (state.active > 0.01f)
        {
            g.setColour (t.accent.withAlpha (state.active));
            g.fillRoundedRectangle (r, radius);
        }
        VoxWaveLookAndFeel::drawGlassPanel (g, t, r, state.hover, radius);
    }
}

void LiquidGlass::paintFallback (juce::Graphics& g)
{
    if (root == nullptr)
        return;

    VoxWaveTheme t;
    {
        const juce::SpinLock::ScopedLockType sl (lock);
        t = theme;
    }
    if (! VoxWaveLookAndFeel::shaderGlass)
    {
        paintClassic (g, t);
        return;
    }
    const auto b = root->getLocalBounds().toFloat();
    g.setGradientFill (juce::ColourGradient (t.backgroundTop, 0.0f, 0.0f, t.backgroundBottom, 0.0f, b.getHeight(), false));
    g.fillAll();
    g.setGradientFill (juce::ColourGradient (t.accent.withAlpha (0.10f), b.getWidth() * 0.16f, 0.0f,
                                             t.accent.withAlpha (0.0f), b.getWidth() * 0.16f, b.getHeight() * 0.45f, true));
    g.fillRect (b);

    for (const auto& it : collectItems())
    {
        auto r = it.logical;
        const auto& s = it.style;
        const auto tint = t.glassTint.interpolatedWith (t.accent, it.state.active);
        if (s.shape == GlassStyle::Shape::circle)
        {
            const float d = juce::jmin (r.getWidth(), r.getHeight());
            r = r.withSizeKeepingCentre (d, d);
            g.setColour (juce::Colours::black.withAlpha (s.shadow * 0.5f));
            g.fillEllipse (r.translated (0.0f, s.shadowOffset));
            g.setGradientFill (juce::ColourGradient (tint.withAlpha (t.isDark ? 0.22f : 0.75f), r.getX(), r.getY(),
                                                     tint.withAlpha (t.isDark ? 0.06f : 0.35f), r.getRight(), r.getBottom(), false));
            g.fillEllipse (r);
            g.setColour (t.glassHighlightStrong);
            g.drawEllipse (r.reduced (0.5f), 1.0f);
        }
        else
        {
            const float radius = s.shape == GlassStyle::Shape::capsule ? juce::jmin (r.getWidth(), r.getHeight()) * 0.5f : s.cornerRadius;
            if (it.state.active > 0.01f)
            {
                g.setColour (t.accent.withAlpha (0.85f * it.state.active));
                g.fillRoundedRectangle (r, radius);
            }
            VoxWaveLookAndFeel::drawGlassPanel (g, t, r, it.state.hover, radius);
        }
    }
}

//==============================================================================
GlassSurface::GlassSurface (juce::Component& o, GlassStyle s) : owner (o), style (s)
{
    surfaces().push_back (this);
    LiquidGlass::surfacesChanged();
}

GlassSurface::~GlassSurface()
{
    surfaces().erase (std::remove (surfaces().begin(), surfaces().end(), this), surfaces().end());
    LiquidGlass::surfacesChanged();
}

const std::vector<GlassSurface*>& GlassSurface::all() { return surfaces(); }

void GlassSurface::setStyle (const GlassStyle& s)
{
    if (! sameStyle (s, style))
    {
        style = s;
        LiquidGlass::surfacesChanged();
    }
}

void GlassSurface::setArea (juce::Rectangle<float> a)
{
    if (! sameRect (a, area))
    {
        area = a;
        LiquidGlass::surfacesChanged();
    }
}

juce::Rectangle<float> GlassSurface::getArea() const
{
    return area.isEmpty() ? owner.getLocalBounds().toFloat() : area;
}

void GlassSurface::setState (const GlassState& s)
{
    if (! sameState (s, state))
    {
        state = s;
        LiquidGlass::surfacesChanged();
    }
}

void GlassSurface::setEnabled (bool e)
{
    if (e != enabled)
    {
        enabled = e;
        LiquidGlass::surfacesChanged();
    }
}
}
