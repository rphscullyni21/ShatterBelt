/*
 *   File: render.cpp
 *   SHATTERBELT - all drawing: world, HUD, menus and the
 *   bloom / chromatic aberration / CRT post-processing.
 */
#include <bit>
#include <cmath>
#include <cstring>
#include "game.h"
#include "tables.h"
#include "util.h"

static void pixelPlanet(gfx::VA& va, sf::Vector2f c, float r, float px, sf::Color dark, sf::Color mid, sf::Color light,
                        float bands, float spin, sf::Color ringCol);

using namespace util;

namespace {

const char* BRIGHT_FRAG = R"(
uniform sampler2D tex;
uniform float threshold;
void main() {
    vec4 c = texture2D(tex, gl_TexCoord[0].xy);
    vec3 b = max(c.rgb - vec3(threshold), 0.0) / (1.0 - threshold);
    gl_FragColor = vec4(b, 1.0);
})";

const char* BLUR_FRAG = R"(
uniform sampler2D source;
uniform vec2 dir;
void main() {
    vec2 uv = gl_TexCoord[0].xy;
    vec4 c = texture2D(source, uv) * 0.227027;
    c += (texture2D(source, uv + dir * 1.384615) + texture2D(source, uv - dir * 1.384615)) * 0.316216;
    c += (texture2D(source, uv + dir * 3.230769) + texture2D(source, uv - dir * 3.230769)) * 0.070270;
    gl_FragColor = c;
})";

const char* POST_FRAG = R"(
uniform sampler2D scene;
uniform sampler2D bloom;
uniform float bloomAmt;
uniform float aberr;
uniform float scan;
uniform float flash;
uniform vec3 flashColor;
uniform sampler2D prev;
uniform float blur;
uniform float cb;      // color-blind filter: 0 off, 1 protan, 2 deutan, 3 tritan
// Daltonize: simulate the color deficiency, then push the colors that would be lost into
// channels the player can still tell apart.
vec3 daltonize(vec3 c) {
    float L = 17.8824 * c.r + 43.5161 * c.g + 4.11935 * c.b;
    float M = 3.45565 * c.r + 27.1554 * c.g + 3.86714 * c.b;
    float S = 0.0299566 * c.r + 0.184309 * c.g + 1.46709 * c.b;
    if (cb < 1.5) L = 2.02344 * M - 2.52581 * S;
    else if (cb < 2.5) M = 0.494207 * L + 1.24827 * S;
    else S = -0.395913 * L + 0.801109 * M;
    vec3 sim = vec3(0.0809444479 * L - 0.130504409 * M + 0.116721066 * S,
                    -0.0102485335 * L + 0.0540193266 * M - 0.113614708 * S,
                    -0.000365296938 * L - 0.00412161469 * M + 0.693511405 * S);
    vec3 err = c - sim;
    return clamp(c + vec3(0.0, 0.7 * err.r + err.g, 0.7 * err.r + err.b), 0.0, 1.0);
}
void main() {
    vec2 uv = gl_TexCoord[0].xy;
    vec2 d = uv - 0.5;
    float r = texture2D(scene, uv + d * aberr).r;
    float g = texture2D(scene, uv).g;
    float b = texture2D(scene, uv - d * aberr).b;
    vec3 col = vec3(r, g, b) + texture2D(bloom, uv).rgb * bloomAmt;
    col *= 1.0 - dot(d, d) * 0.8 * scan;
    col *= 1.0 - scan * 0.16 * (0.5 + 0.5 * sin(gl_FragCoord.y * 3.14159));
    col = mix(col, flashColor, flash);
    if (cb > 0.5) col = daltonize(clamp(col, 0.0, 1.0));
    col = mix(col, texture2D(prev, vec2(uv.x, 1.0 - uv.y)).rgb, blur);
    gl_FragColor = vec4(col, 1.0);
})";

}  // namespace

void Game::setupPost() {
    (void)m_scene.resize({static_cast<unsigned>(W), static_cast<unsigned>(H)});
    (void)m_final.resize({static_cast<unsigned>(W), static_cast<unsigned>(H)});
    (void)m_prevFrame.resize({static_cast<unsigned>(W), static_cast<unsigned>(H)});
    (void)m_bloomA.resize({static_cast<unsigned>(W / 4), static_cast<unsigned>(H / 4)});
    (void)m_bloomB.resize({static_cast<unsigned>(W / 4), static_cast<unsigned>(H / 4)});
    m_scene.setSmooth(true);
    m_bloomA.setSmooth(true);
    m_bloomB.setSmooth(true);
    m_shaders = sf::Shader::isAvailable() &&
                m_bright.loadFromMemory(std::string(BRIGHT_FRAG), sf::Shader::Type::Fragment) &&
                m_blur.loadFromMemory(std::string(BLUR_FRAG), sf::Shader::Type::Fragment) &&
                m_post.loadFromMemory(std::string(POST_FRAG), sf::Shader::Type::Fragment);
}

void Game::updateLetterbox() {
    sf::Vector2u ws = m_window.getSize();
    float sx = ws.x / W, sy = ws.y / H, s = std::min(sx, sy);
    float vw = W * s / ws.x, vh = H * s / ws.y;
    m_letterbox = sf::View(sf::FloatRect({0.f, 0.f}, {W, H}));
    m_letterbox.setViewport(sf::FloatRect({(1.f - vw) / 2.f, (1.f - vh) / 2.f}, {vw, vh}));
}

// ANTIMATTER white-out: snaps to white, holds, then fades back. Much softer with flashes reduced.
void Game::drawAntimatter(sf::RenderTarget& rt) {
    if (m_antiT <= 0.f) return;
    float e = ANTI_TIME - m_antiT;
    float a = e < 0.15f ? e / 0.15f : e < 2.5f ? 1.f : std::max(0.f, m_antiT / (ANTI_TIME - 2.5f));
    a *= m_set.flashes ? 1.f : 0.35f;
    sf::RectangleShape f({W, H});
    f.setFillColor(sf::Color(255, 255, 255, u8(255 * a)));
    rt.draw(f);
    if (e > 0.4f && e < 3.4f) {
        float ta = std::min({1.f, (e - 0.4f) * 2.f, (3.4f - e) * 2.f});
        auto line = [&](const char* s, float y, unsigned size, sf::Color c) {
            sf::Text t(m_font, s, size);
            t.setFillColor(util::alpha(c, ta * 255.f));
            sf::FloatRect b = t.getLocalBounds();
            t.setOrigin({std::round(b.position.x + b.size.x / 2), std::round(b.position.y + b.size.y / 2)});
            t.setPosition({W / 2, y});
            rt.draw(t);
        };
        sf::Color ink = m_set.flashes ? sf::Color(30, 20, 50) : sf::Color::White;
        line("ANTIMATTER", H / 2 - 30.f, 48, ink);
        line("THE MYTH WAS TRUE", H / 2 + 30.f, 16, ink);
    }
}

void Game::text(const std::string& s, sf::Vector2f pos, unsigned size, sf::Color col, float align, float outline) {
    // One sf::Text is reused for every label (a fresh one per call allocated its vertex
    // buffers dozens of times a frame).
    if (!m_textObj) { m_textObj.emplace(m_font, "", size); m_textObj->setLineSpacing(1.6f); }   // the pixel font packs lines too tightly by default
    sf::Text& t = *m_textObj;
    t.setString(s);
    t.setCharacterSize(size);
    t.setFillColor(col);
    t.setOutlineThickness(outline > 0.f ? outline : 0.f);
    t.setOutlineColor(sf::Color(0, 0, 0, col.a));
    sf::FloatRect b = t.getLocalBounds();
    t.setOrigin({std::round(b.position.x + b.size.x * align), std::round(b.position.y + b.size.y * 0.5f)});
    t.setPosition({std::round(pos.x), std::round(pos.y)});
    m_scene.draw(t);
}

sf::Color Game::rockColor(const Rock& rk) const {
    if (cheat(Cheat::Cheese) && rk.kind == RockKind::Normal) return {200, 160, 60};   // CHEESE BELT
    if (has(Mutator::Disco)) return hsv(m_time * 140.f + rk.pos.x * 0.3f + rk.pos.y * 0.2f, 0.75f, 0.95f);
    switch (rk.kind) {
        case RockKind::Explosive: return {130, 55, 38};
        case RockKind::Gold: return {220, 175, 55};
        case RockKind::Ice: return {120, 180, 225};
        case RockKind::Angry: return {125, 62, 70};
        case RockKind::Splitter: return {105, 75, 150};
        default: return {120, 120, 120};   // the original grey
    }
}

// The ship: a compact twin-engine fighter. Design notes:
//  - The silhouette is an arrowhead, so you can read its heading at a glance even in chaos.
//  - The hull fits the collision circle (nose pokes out ~35%, wings stay inside it), so what
//    you see is what can get hit. The hitbox is slightly forgiving, never unfair.
//  - Guns sit in the nose, where bullets come out. Flames come out of the two visible nozzles.
//  - Port/starboard nav lights (red left, green right) tell you which way you're rolling.
//  - The red nose stripe is the original ship's red nose line, kept as a homage.
void Game::drawShipShape(gfx::VA& va, gfx::VA& glow, sf::Vector2f pos, float angle, float r, sf::Color body, float a, int skin) {
    float cs = std::cos(rad(angle)), sn = std::sin(rad(angle));
    auto P = [&](float x, float y) { return pos + sf::Vector2f{x * cs - y * sn, x * sn + y * cs} * r; };
    auto A = [&](sf::Color c, float k = 1.f) { return util::alpha(c, a * k); };
    if (skin < 0) skin = m_save.skin;
    const SkinInfo& sk = SKINS[skin];
    if (body == sf::Color::White) body = sk.rainbow ? hsv(m_time * 200.f + pos.x * 0.2f, 0.55f, 1.f) : sk.hull;
    sf::Color accent = sk.rainbow ? hsv(m_time * 200.f + 180.f, 1.f, 1.f) : sk.accent;

    if (sk.style == SkinStyle::Original) {   // the CS 162 ship, exactly: white disc, red nose line
        gfx::glow(glow, pos, r * 2.4f, util::alpha(body, 25.f * a / 255.f));
        gfx::circle(va, pos, r, A(body), 28);
        gfx::line(va, pos, pos + dir(angle) * r, std::max(2.f, r * 0.15f), A(accent));
        return;
    }
    if (sk.style == SkinStyle::Rock) {
        static const std::vector<sf::Vector2f> ROCK = {{1.f, 0.f}, {0.7f, 0.62f}, {0.1f, 0.95f}, {-0.55f, 0.8f}, {-0.95f, 0.25f},
                                                       {-0.88f, -0.4f}, {-0.4f, -0.9f}, {0.25f, -0.92f}, {0.78f, -0.55f}};
        gfx::glow(glow, pos, r * 2.2f, util::alpha(accent, 30.f * a / 255.f));
        gfx::poly(va, pos, ROCK, angle, r * 1.1f, A(body), A(mix(body, sf::Color::White, 0.15f)));
        gfx::polyOutline(va, pos, ROCK, angle, r * 1.1f, std::max(1.5f, r * 0.12f), A(mix(body, sf::Color::White, 0.4f)));
        for (int e = -1; e <= 1; e += 2) {
            sf::Vector2f ep = P(0.25f, e * 0.36f);
            gfx::circle(va, ep, r * 0.24f, A(sf::Color(250, 240, 230)), 12);
            gfx::circle(va, ep + dir(angle) * r * 0.1f, r * 0.12f, A(accent), 10);
        }
        gfx::line(va, P(0.62f, -0.2f), P(0.62f, 0.2f), std::max(1.5f, r * 0.1f), A(sf::Color(30, 10, 10)));
        return;
    }
    if (sk.style == SkinStyle::Saucer) {
        gfx::glow(glow, pos, r * 2.4f, util::alpha(accent, 40.f * a / 255.f));
        gfx::ellipse(va, pos - sf::Vector2f{0, r * 0.35f}, r * 0.55f, r * 0.5f, A(sf::Color(120, 255, 200), 0.7f));
        gfx::ellipse(va, pos, r * 1.32f, r * 0.5f, A(accent));
        gfx::ellipse(va, pos, r * 1.25f, r * 0.43f, A(body));
        for (int i = 0; i < 5; i++)
            gfx::circle(va, pos + sf::Vector2f{(i - 2) * r * 0.45f, r * 0.12f}, std::max(1.f, r * 0.08f), A(hsv(m_time * 400.f + i * 72.f, 1.f, 1.f)), 8);
        // heading pointer so you always know where the gun is aimed
        gfx::tri(va, pos + dir(angle) * r * 1.6f, pos + dir(angle + 18.f) * r * 1.15f, pos + dir(angle - 18.f) * r * 1.15f, A(accent));
        return;
    }
    // ---- the sci-fi nod skins (original designs)
    auto oval = [](float rx, float ry, int n = 18) {   // an ellipse as polygon points, rotatable with the ship
        std::vector<sf::Vector2f> v;
        for (int i = 0; i < n; i++) v.push_back({std::cos(i * 2 * PI / n) * rx, std::sin(i * 2 * PI / n) * ry});
        return v;
    };
    auto shape = [&](sf::Vector2f at, const std::vector<sf::Vector2f>& pts, sf::Color c, float k = 1.f) {
        gfx::poly(va, P(at.x, at.y), pts, angle, r * k, A(c), A(mix(c, sf::Color::White, 0.12f)));
    };
    if (sk.style == SkinStyle::Hauler) {   // a scrappy delivery hauler: cargo box, bubble cab, one big engine
        sf::Color dark = scale(body, 0.6f);
        gfx::glow(glow, pos, r * 2.3f, util::alpha(body, 22.f * a / 255.f));
        gfx::glow(glow, P(-1.15f, 0.f), r * 0.6f, A(sk.flame, 0.6f), 10);
        gfx::quad(va, P(-0.95f, -0.3f), P(-0.7f, -0.3f), P(-0.7f, 0.3f), P(-0.95f, 0.3f), A(sf::Color(70, 70, 80)));   // engine bell
        gfx::quad(va, P(-0.75f, -0.6f), P(0.25f, -0.6f), P(0.25f, 0.6f), P(-0.75f, 0.6f), A(body));                    // cargo box
        gfx::line(va, P(-0.25f, -0.6f), P(-0.25f, 0.6f), std::max(1.f, r * 0.06f), A(dark));
        gfx::line(va, P(-0.7f, 0.f), P(0.2f, 0.f), std::max(1.f, r * 0.08f), A(accent));                                 // company stripe
        shape({0.45f, 0.f}, oval(0.5f, 0.5f), body);                                                                     // rounded cab
        shape({0.55f, 0.f}, oval(0.28f, 0.34f), sf::Color(90, 200, 220));                                                // windshield
        gfx::circle(va, P(-0.5f, -0.38f), std::max(1.f, r * 0.1f), A(sf::Color(90, 200, 220)), 8);                      // porthole
        gfx::tri(va, P(-0.6f, 0.6f), P(-0.2f, 0.6f), P(-0.75f, 0.95f), A(dark));                                         // little fins
        gfx::tri(va, P(-0.6f, -0.6f), P(-0.2f, -0.6f), P(-0.75f, -0.95f), A(dark));
        return;
    }
    if (sk.style == SkinStyle::Junker) {   // a mad inventor's junk saucer: lopsided, patched, pipes everywhere
        gfx::glow(glow, pos, r * 2.4f, util::alpha(accent, 30.f * a / 255.f));
        for (int e = -1; e <= 1; e += 2) {
            gfx::line(va, P(-0.6f, e * 0.35f), P(-1.2f, e * 0.45f), std::max(1.5f, r * 0.16f), A(sf::Color(90, 80, 70)));   // exhaust pipes
            gfx::glow(glow, P(-1.25f, e * 0.45f), r * 0.35f, A(sk.flame, 0.6f), 8);
        }
        shape({0.f, 0.f}, oval(1.15f, 0.8f, 16), body);
        shape({-0.35f, 0.35f}, oval(0.35f, 0.25f, 8), mix(body, sf::Color(140, 90, 60), 0.5f));   // rusty patch
        shape({0.2f, -0.45f}, oval(0.3f, 0.2f, 8), scale(body, 0.75f));                           // another patch
        gfx::line(va, P(-0.2f, -0.75f), P(0.5f, 0.6f), std::max(1.f, r * 0.12f), A(sf::Color(170, 170, 160)));   // duct tape
        shape({0.35f, 0.05f}, oval(0.42f, 0.38f, 14), sf::Color(110, 190, 160));                   // bubble cockpit
        gfx::line(va, P(-0.1f, 0.6f), P(-0.4f, 1.15f), std::max(1.f, r * 0.05f), A(sf::Color(200, 200, 200)));   // bent antenna
        gfx::circle(va, P(-0.4f, 1.15f), std::max(1.f, r * 0.1f), A(sf::Color(255, 80, 80)), 8);
        gfx::tri(va, P(1.5f, 0.f), P(1.15f, 0.2f), P(1.15f, -0.2f), A(accent));                      // where the gun points
        return;
    }
    if (sk.style == SkinStyle::Cruiser) {   // a stately exploration cruiser with a glowing ring drive
        gfx::glow(glow, pos, r * 2.4f, util::alpha(accent, 28.f * a / 255.f));
        gfx::poly(va, pos, {{1.45f, 0.f}, {0.6f, -0.32f}, {-0.9f, -0.26f}, {-1.1f, 0.f}, {-0.9f, 0.26f}, {0.6f, 0.32f}}, angle, r, A(body), A(mix(body, sf::Color::White, 0.2f)));
        gfx::line(va, P(0.9f, 0.f), P(-0.8f, 0.f), std::max(1.f, r * 0.08f), A(accent));
        gfx::ring(va, pos, r * 0.82f, std::max(2.f, r * 0.16f), A(scale(body, 0.75f)), 24);        // the ring drive
        gfx::ring(glow, pos, r * 0.82f, std::max(2.f, r * 0.1f), A(accent, 0.7f), 24);
        for (int i = 0; i < 4; i++) gfx::circle(va, pos + dir(angle + 45.f + i * 90.f) * r * 0.82f, std::max(1.f, r * 0.1f), A(accent), 8);
        gfx::circle(va, P(0.95f, 0.f), std::max(1.f, r * 0.14f), A(sf::Color(150, 220, 255)), 10);      // bridge dome
        gfx::glow(glow, P(-1.1f, 0.f), r * 0.5f, A(sk.flame, 0.6f), 10);
        return;
    }
    if (sk.style == SkinStyle::Rocket) {   // a pulp-magazine rocket: fins, portholes, red nose cone
        gfx::glow(glow, pos, r * 2.3f, util::alpha(body, 22.f * a / 255.f));
        for (int e = -1; e <= 1; e += 2)
            gfx::tri(va, P(-0.3f, e * 0.3f), P(-1.05f, e * 0.95f), P(-0.95f, e * 0.25f), A(accent));          // swept fins
        shape({-0.05f, 0.f}, oval(1.05f, 0.38f, 20), body);
        gfx::tri(va, P(1.45f, 0.f), P(0.75f, -0.3f), P(0.75f, 0.3f), A(accent));                                // nose cone
        for (int i = 0; i < 3; i++) {
            gfx::circle(va, P(0.45f - i * 0.4f, 0.f), std::max(1.f, r * 0.13f), A(sf::Color(60, 60, 70)), 10);
            gfx::circle(va, P(0.45f - i * 0.4f, 0.f), std::max(1.f, r * 0.08f), A(sf::Color(150, 220, 255)), 10);
        }
        gfx::line(va, P(-0.95f, 0.f), P(-1.2f, 0.f), std::max(1.f, r * 0.2f), A(sf::Color(90, 90, 100)));
        gfx::glow(glow, P(-1.25f, 0.f), r * 0.5f, A(sk.flame, 0.6f), 10);
        return;
    }
    static const sf::Vector2f HULL[] = {
        {1.35f, 0.f}, {0.55f, -0.26f}, {0.15f, -0.34f}, {-0.5f, -0.98f}, {-0.78f, -0.94f}, {-0.55f, -0.42f},
        {-0.86f, -0.34f}, {-0.72f, 0.f}, {-0.86f, 0.34f}, {-0.55f, 0.42f}, {-0.78f, 0.94f}, {-0.5f, 0.98f},
        {0.15f, 0.34f}, {0.55f, 0.26f}};
    const int n = 14;
    sf::Color hull = mix(scale(body, 0.78f), sf::Color(150, 165, 200), skin == 0 ? 0.25f : 0.1f), dark = mix(scale(body, 0.38f), sf::Color(50, 60, 90), 0.4f), edge = sf::Color(20, 24, 36);

    gfx::glow(glow, pos, r * 2.4f, util::alpha(body, 22.f * a / 255.f));
    // outline (slightly larger hull in dark), then the hull itself
    for (int i = 0; i < n; i++) {
        sf::Vector2f p0 = HULL[i] * 1.12f, p1 = HULL[(i + 1) % n] * 1.12f;
        gfx::tri(va, P(-0.05f, 0), P(p0.x - 0.05f, p0.y), P(p1.x - 0.05f, p1.y), A(edge));
    }
    for (int i = 0; i < n; i++)
        gfx::tri(va, pos, P(HULL[i].x, HULL[i].y), P(HULL[(i + 1) % n].x, HULL[(i + 1) % n].y), A(mix(hull, sf::Color::White, 0.2f)), A(hull), A(scale(hull, 0.85f)));
    // darker wing panels
    for (int sgn = -1; sgn <= 1; sgn += 2)
        gfx::tri(va, P(0.05f, sgn * 0.36f), P(-0.5f, sgn * 0.9f), P(-0.5f, sgn * 0.42f), A(dark));
    // engine pods and nozzles
    for (int sgn = -1; sgn <= 1; sgn += 2) {
        gfx::quad(va, P(-0.2f, sgn * 0.16f), P(-0.2f, sgn * 0.36f), P(-0.9f, sgn * 0.36f), P(-0.9f, sgn * 0.16f), A(dark));
        gfx::glow(glow, P(-0.9f, sgn * 0.26f), r * 0.45f, A(sf::Color(255, 160, 60), 0.6f), 10);
    }
    // red nose stripe (the original's red nose line) and gun muzzle
    gfx::line(va, P(0.55f, 0.f), P(1.3f, 0.f), std::max(1.5f, r * 0.14f), A(accent));
    // cockpit
        gfx::poly(va, P(0.36f, 0.f), {{1.f, 0.f}, {-0.2f, -0.65f}, {-0.9f, -0.5f}, {-0.9f, 0.5f}, {-0.2f, 0.65f}}, angle, r * 0.24f,
              A(sf::Color(40, 120, 190)), A(sf::Color(150, 220, 255)));
    // nav lights
    bool blink = std::fmod(m_time, 1.f) < 0.5f;
    gfx::circle(va, P(-0.6f, -0.95f), std::max(1.f, r * 0.09f), A(sf::Color(255, 40, 40)), 8);
    gfx::circle(va, P(-0.6f, 0.95f), std::max(1.f, r * 0.09f), A(sf::Color(40, 255, 80)), 8);
    if (blink) {
        gfx::glow(glow, P(-0.6f, -0.95f), r * 0.4f, A(sf::Color(255, 40, 40), 0.8f), 8);
        gfx::glow(glow, P(-0.6f, 0.95f), r * 0.4f, A(sf::Color(40, 255, 80), 0.8f), 8);
    }
}

// ======================================================================= frame

void Game::render() {
    m_bg.clear(); m_main.clear(); m_fx.clear(); m_top.clear(); m_shipMain.clear(); m_shipFx.clear();
    m_hits.clear();
    {
        static sf::Clock fpsClock;
        float f = fpsClock.restart().asSeconds();
        if (f > 0.f) m_fps += (1.f / f - m_fps) * 0.05f;
    }
    m_window.setMouseCursorVisible(m_state != State::Playing);

    float sh = m_trauma * m_trauma;
    m_shakeOff = randDir() * sh * 26.f;
    sf::View v(sf::FloatRect({0.f, 0.f}, {W, H}));
    v.move(m_shakeOff);
    v.setRotation(sf::degrees(frand(-1.f, 1.f) * sh * 2.5f));
    if (m_boss && m_phase == Phase::BossIntro && (m_state == State::Playing || m_state == State::Paused)) {   // cutscene camera
        float e = cutsceneEnv();
        e = e * e * (3.f - 2.f * e);
        sf::Vector2f target{std::clamp(m_boss->pos.x, W * 0.35f, W * 0.65f), std::clamp(m_boss->pos.y, H * 0.3f, H * 0.7f)};
        v.setCenter(v.getCenter() + (target - sf::Vector2f{W / 2, H / 2}) * e);
        v.zoom(1.f - 0.3f * e);
    }
    sf::Color bgc(5, 6, 14);
    if (has(Mutator::Disco) && m_state == State::Playing) bgc = hsv(m_time * 50.f, 0.7f, 0.1f);
    if (m_odT > 0.f) bgc = hsv(m_time * 200.f, 0.8f, 0.07f);
    m_scene.clear(bgc);
    m_scene.setView(v);
    drawWorld();
    {   // round 6 layers: googly eyes, detour objects, allies, pit crews, pop-up ads, comic bursts
        bool live = m_state == State::Playing || m_state == State::Paused || m_state == State::LevelUp || m_state == State::Chart
                    || m_state == State::Event || m_state == State::Continue || settingsOverPause();
        drawGoogly();
        if (live) { drawQuestWorld(); drawAlliesWorld(); drawMedics(); drawVirusesWorld(); drawArcadeWorld(); drawAds(); drawBursts(); }
    }
    m_scene.setView(m_scene.getDefaultView());

    switch (m_state) {
        case State::Title: drawTitle(); break;
        case State::Playing: drawHud(); drawEvoBanner(); drawCrosshair(); break;
        case State::Paused: {
            drawHud();
            gfx::rect(m_top, {0, 0}, {W, H}, sf::Color(0, 0, 0, 160));
            m_scene.draw(m_top);
            m_top.clear();
            // same framed box and arrow cursor as the title menu
            const float bw = 420.f, bh = 270.f, bx = W / 2 - bw / 2, by = H / 2 - 120.f;
            gfx::VA ui{sf::PrimitiveType::Triangles};
            gfx::pixelFrame(ui, {bx, by}, {bw, bh}, sf::Color(96, 72, 190), sf::Color(10, 8, 28, 235));
            gfx::rect(ui, {bx + 20.f, by + 74.f}, {bw - 40.f, 2.f}, sf::Color(50, 40, 100));
            float bob = std::floor(std::sin(m_time * 6.f) * 2.f + 2.f) * 2.f;
            const char* items[] = {"RESUME", "SETTINGS", "QUIT TO TITLE", "QUIT GAME"};
            for (int i = 0; i < 4; i++) {
                float y = by + 110.f + i * 40.f;
                if (i == m_pauseSel) {
                    gfx::rect(ui, {bx + 12.f, y - 14.f}, {bw - 24.f, 28.f}, sf::Color(60, 36, 120, 200));
                    gfx::pixelArrow(ui, {bx + 50.f + bob, y}, 3.f, 1, sf::Color(250, 190, 45));
                    gfx::pixelArrow(ui, {bx + bw - 50.f - bob, y}, 3.f, -1, sf::Color(250, 190, 45));
                }
                hit(sf::FloatRect({bx + 12.f, y - 16.f}, {bw - 24.f, 32.f}), 500 + i);
            }
            m_scene.draw(ui);
            text("PAUSED", {W / 2, by + 40.f}, 30, sf::Color(250, 190, 45), 0.5f, 3.f);
            for (int i = 0; i < 4; i++) {
                bool s = i == m_pauseSel;
                sf::Color c = i == 3 ? (s ? sf::Color(255, 110, 100) : sf::Color(170, 90, 100)) : (s ? sf::Color::White : sf::Color(170, 165, 200));
                text(items[i], {W / 2, by + 110.f + i * 40.f}, s ? 16 : 14, c, 0.5f, 2.f);
            }
            break;
        }
        case State::GameOver: drawGameOver(); break;
        case State::Continue: drawHud(); drawContinue(); break;
        case State::Cheats: if (m_cheatBack == State::Settings && m_settingsBack == State::Paused) drawHud(); drawCheatEntry(); break;
        case State::Hangar: drawHangar(); break;
        case State::Achievements: drawAchievements(); break;
        case State::Chart: drawHud(); drawChart(); break;
        case State::Event: drawHud(); drawEvent(); break;
        case State::Scores: drawScoreboard(); break;
        case State::LevelUp: drawHud(); drawLevelUp(); break;
        case State::Controls: drawControls(); break;
        case State::Guide: drawGuide(); break;
        case State::Replay: drawReplay(); break;
        case State::Settings: drawSettings(); break;
    }
    drawToast();
    drawConfirm();   // the quit pop-up sits over everything
    if (m_set.fps) text(std::to_string(static_cast<int>(m_fps + 0.5f)) + " FPS", {W - 8.f, H - 10.f}, 8, sf::Color(120, 255, 120), 1.f, 2.f);
    m_scene.display();

    m_window.clear(sf::Color::Black);
    m_window.setView(m_letterbox);
    sf::Sprite scene(m_scene.getTexture());
    if (m_shaders) {
        if (m_set.bloom) {
        sf::Sprite small(m_scene.getTexture());
        small.setScale({0.25f, 0.25f});
        m_bright.setUniform("tex", sf::Shader::CurrentTexture);
        m_bright.setUniform("threshold", 0.6f);
        m_bloomA.clear(sf::Color::Black);
        m_bloomA.draw(small, &m_bright);
        m_bloomA.display();
        for (int i = 0; i < 2; i++) {
            float k = 1.f + i;
            m_blur.setUniform("source", sf::Shader::CurrentTexture);
            m_blur.setUniform("dir", sf::Glsl::Vec2(k * 4.f / W, 0.f));
            sf::Sprite a(m_bloomA.getTexture());
            m_bloomB.clear(sf::Color::Black);
            m_bloomB.draw(a, &m_blur);
            m_bloomB.display();
            m_blur.setUniform("dir", sf::Glsl::Vec2(0.f, k * 4.f / H));
            sf::Sprite b(m_bloomB.getTexture());
            m_bloomA.clear(sf::Color::Black);
            m_bloomA.draw(b, &m_blur);
            m_bloomA.display();
        }
        }
        m_post.setUniform("scene", sf::Shader::CurrentTexture);
        m_post.setUniform("bloom", m_bloomA.getTexture());
        m_post.setUniform("bloomAmt", !m_set.bloom ? 0.f : (m_odT > 0.f ? 1.25f : 0.85f) * (m_set.calm ? 0.45f : 1.f));
        m_post.setUniform("aberr", m_set.aberration ? m_aberr + (m_set.crt ? 0.004f : 0.f) + (m_odT > 0.f ? 0.003f : 0.f) : 0.f);
        m_post.setUniform("prev", m_prevFrame);
        m_post.setUniform("blur", m_set.motionBlur && m_state == State::Playing ? 0.5f : 0.f);
        m_post.setUniform("cb", static_cast<float>(m_set.colorFilter));
        m_post.setUniform("scan", m_set.crt ? 1.f : 0.f);
        m_post.setUniform("flash", std::min(m_flash, 0.5f) * (m_set.flashes ? 1.f : 0.2f));
        m_post.setUniform("flashColor", sf::Glsl::Vec3(m_flashCol.r / 255.f, m_flashCol.g / 255.f, m_flashCol.b / 255.f));
        m_final.clear();
        m_final.draw(scene, &m_post);
        drawBlind(m_final);
        drawAntimatter(m_final);
        m_final.display();
        m_prevFrame.update(m_final.getTexture());   // for motion blur next frame
        captureReplay(m_final.getTexture());   // before the window draw, so the window's context is the active one after
        m_window.draw(sf::Sprite(m_final.getTexture()));
    } else {
        captureReplay(m_scene.getTexture());
        m_window.draw(scene);
        drawBlind(m_window);
        drawAntimatter(m_window);
        if (m_flash > 0.f) {
            sf::RectangleShape f({W, H});
            f.setFillColor(util::alpha(m_flashCol, m_flash * (m_set.flashes ? 200.f : 40.f)));
            m_window.draw(f);
        }
    }
}

// ======================================================================= world

void Game::drawWorld() {
    bool playing = m_state == State::Playing || m_state == State::Paused || m_state == State::LevelUp || m_state == State::Chart || m_state == State::Event || m_state == State::Continue || settingsOverPause();
    bool disco = has(Mutator::Disco) && playing;
    sf::Vector2f camVel = m_ships[0].vel;

    // ---- nebula and stars
    static const struct { float x, y, r, h; } NEB[] = {{200, 160, 420, 250}, {1050, 540, 480, 290}, {760, 120, 300, 200}, {380, 620, 360, 320}, {1150, 140, 260, 220}};
    for (auto& n : NEB) gfx::glow(m_bg, {n.x, n.y}, n.r, hsv(n.h + (playing ? m_bgHue : 0.f) + (disco || m_odT > 0 ? m_time * 120.f : 0.f), 0.7f, 1.f, 16.f), 36);
    for (auto& st : m_stars) {
        float b = (0.35f + 0.65f * st.depth) * (0.7f + 0.3f * std::sin(m_time * 3.f + st.tw));
        float sz = 0.8f + st.depth * 1.6f;
        sf::Color c = (disco || m_odT > 0.f) ? hsv(st.tw * 60.f + m_time * 200.f, 0.3f, 1.f, b * 170) : sf::Color(200, 210, 255, u8(b * 255));
        sf::Vector2f p = st.pos;
        if (m_odT > 0.f) gfx::line(m_bg, p, p - camVel * 0.04f * st.depth - sf::Vector2f{12.f * st.depth, 0}, sz, c, util::alpha(c, 0));
        else gfx::rect(m_bg, p, {sz, sz}, c);
    }

    if (playing && !m_set.calm) drawScenery();

    // ---- gravity well
    if (has(Mutator::GravityWell) && playing) {
        sf::Vector2f c{W / 2, H / 2};
        gfx::glow(m_bg, c, 260.f, sf::Color(140, 60, 255, 50));
        for (int k = 0; k < 4; k++)
            for (int i = 0; i < 34; i++) {
                float a0 = -m_time * 120.f + k * 90.f + i * 9.f, a1 = a0 + 9.f;
                float r0 = 36.f + i * 6.f, r1 = r0 + 6.f;
                sf::Color col = hsv(280 - i * 3.f, 0.8f, 1.f, 200.f * (1.f - i / 34.f));
                gfx::line(m_fx, c + dir(a0) * r0, c + dir(a1) * r1, 3.f, col);
            }
        gfx::circle(m_main, c, 34.f, sf::Color::Black, 32);
        gfx::ring(m_fx, c, 35.f, 3.f, sf::Color(255, 180, 255), 32);
    }

    // ---- rocks
    for (const auto& r : m_rocks) {
        sf::Color c = rockColor(r);
        if (r.flash > 0.f) c = mix(c, sf::Color::White, 0.8f);
        sf::Color outline = mix(c, sf::Color::White, 0.45f);
        float pulse = 0.5f + 0.5f * std::sin(m_time * 8.f + r.pos.x);
        if (r.kind == RockKind::Explosive) {
            outline = mix(sf::Color(255, 90, 30), sf::Color(255, 220, 80), pulse);
            gfx::glow(m_fx, r.pos, r.r * 1.6f, sf::Color(255, 90, 30, u8(30 + 40 * pulse)));
        }
        if (r.kind == RockKind::Gold) gfx::glow(m_fx, r.pos, r.r * 1.8f, sf::Color(255, 210, 80, 50));
        if (r.kind == RockKind::Ice) gfx::glow(m_fx, r.pos, r.r * 1.5f, sf::Color(120, 200, 255, 30));
        if (r.kind == RockKind::Angry) gfx::glow(m_fx, r.pos, r.r * 1.5f, sf::Color(255, 40, 40, 30));
        gfx::poly(m_main, r.pos, r.shape, r.rot, r.r, c, mix(c, sf::Color::White, 0.15f));
        if (cheat(Cheat::Cheese) && r.kind == RockKind::Normal)   // CHEESE BELT: the holes
            for (int h = 0; h < 3; h++) {
                float a = r.rot + h * 127.f + r.size * 40.f;
                gfx::circle(m_main, r.pos + dir(a) * r.r * (0.25f + 0.2f * h), r.r * (0.16f - 0.03f * h), sf::Color(130, 95, 30), 12);
            }
        gfx::polyOutline(m_main, r.pos, r.shape, r.rot, r.r, r.size >= 3 ? 2.5f : 2.f, outline);
        if (r.kind == RockKind::Explosive)
            for (size_t i = 0; i < r.shape.size(); i += 3) {
                sf::Vector2f p = r.shape[i];
                float cs = std::cos(rad(r.rot)), sn = std::sin(rad(r.rot));
                sf::Vector2f w = r.pos + sf::Vector2f{p.x * cs - p.y * sn, p.x * sn + p.y * cs} * r.r * 0.8f;
                gfx::line(m_fx, r.pos, w, 2.f, sf::Color(255, 160, 40, u8(120 + 120 * pulse)));
            }
        if (r.kind == RockKind::Splitter) {
            gfx::line(m_fx, r.pos + dir(r.rot) * r.r * 0.7f, r.pos - dir(r.rot) * r.r * 0.7f, 2.f, sf::Color(200, 120, 255, 200));
            gfx::line(m_fx, r.pos + dir(r.rot + 90) * r.r * 0.7f, r.pos - dir(r.rot + 90) * r.r * 0.7f, 2.f, sf::Color(200, 120, 255, 200));
        }
        if (r.kind == RockKind::Angry) {   // grumpy little faces that stare at you
            const Ship& tgt = nearestShip(r.pos);
            sf::Vector2f look = tgt.alive ? norm(wrapDelta(r.pos, tgt.pos)) : sf::Vector2f{0, 1};
            for (int e = -1; e <= 1; e += 2) {
                sf::Vector2f ep = r.pos + sf::Vector2f{e * r.r * 0.32f, -r.r * 0.08f};
                float er = std::max(2.5f, r.r * 0.2f);
                gfx::circle(m_main, ep, er, sf::Color(255, 235, 220), 12);
                gfx::circle(m_main, ep + look * er * 0.4f, er * 0.5f, sf::Color(200, 0, 0), 10);
                gfx::glow(m_fx, ep + look * er * 0.4f, er * 1.5f, sf::Color(255, 0, 0, 120), 10);
                gfx::line(m_main, ep + sf::Vector2f{-e * er * 1.2f, -er * 1.6f}, ep + sf::Vector2f{e * er * 1.1f, -er * 0.8f}, std::max(2.f, er * 0.5f), sf::Color(30, 10, 10));
            }
        }
    }

    // ---- shards
    static const std::vector<sf::Vector2f> DIAMOND = {{1.f, 0.f}, {0.f, 0.6f}, {-1.f, 0.f}, {0.f, -0.6f}};
    for (const auto& sh : m_shards) {
        if (sh.life < 2.f && std::fmod(sh.t, 0.16f) < 0.08f) continue;
        float sz = sh.value > 1 ? 8.f : 6.f;
        sf::Color c = hsv(190.f + 40.f * std::sin(sh.t * 4.f + sh.pos.x), 0.6f, 1.f);
        gfx::glow(m_fx, sh.pos, sz * 3.f, util::alpha(c, 80), 10);
        gfx::poly(m_fx, sh.pos, DIAMOND, sh.t * 200.f, sz, c, sf::Color::White);
    }

    // ---- ghost wingman
    if (m_ghostT > 0.f && m_ships[GHOST].alive && playing) {
        const Ship& g = m_ships[GHOST];
        float a = m_ghostT < 3.f ? 80.f + 80.f * std::sin(m_time * 20.f) : 150.f;
        gfx::glow(m_fx, g.pos, g.r * 3.f, sf::Color(120, 220, 255, 50));
        if (g.thrusting) gfx::glow(m_fx, g.pos - dir(g.angle) * g.r * 1.3f, g.r, sf::Color(140, 220, 255, 140));
        drawShipShape(m_main, m_fx, g.pos, g.angle, g.r, sf::Color(150, 230, 255), a, 0);
    }

    // ---- prizes from loot boxes (fly over them)
    for (const auto& pr : m_prizes) {
        if (pr.life < 3.f && std::fmod(pr.t, 0.2f) < 0.1f) continue;
        if (pr.kind == PrizeKind::Antimatter) {   // a black hole of a star with a white rim
            float k = 1.f + 0.25f * std::sin(pr.t * 5.f);
            gfx::glow(m_fx, pr.pos, 110.f * k, sf::Color(255, 255, 255, 120));
            for (int i = 0; i < 3; i++) gfx::glow(m_fx, pr.pos + dir(pr.t * 160.f + i * 120.f) * 34.f * k, 10.f, sf::Color(200, 160, 255));
            std::vector<sf::Vector2f> star;
            for (int i = 0; i < 16; i++) star.push_back(dir(i * 22.5f) * (i % 2 ? 0.4f : 1.f));
            gfx::poly(m_main, pr.pos, star, -pr.t * 120.f, 22.f * k, sf::Color::Black, sf::Color(20, 0, 40));
            gfx::polyOutline(m_main, pr.pos, star, -pr.t * 120.f, 22.f * k, 3.f, sf::Color::White);
            continue;
        }
        bool special = pr.kind == PrizeKind::God || pr.kind == PrizeKind::Ghost;
        sf::Color c = pr.kind == PrizeKind::God ? hsv(m_time * 300.f, 0.4f, 1.f) : pr.kind == PrizeKind::Ghost ? sf::Color(140, 220, 255) : sf::Color(255, 210, 80);
        float k = 1.f + 0.15f * std::sin(pr.t * 8.f);
        gfx::glow(m_fx, pr.pos, (special ? 70.f : 45.f) * k, util::alpha(c, 110));
        std::vector<sf::Vector2f> star;
        for (int i = 0; i < 10; i++) star.push_back(dir(i * 36.f) * (i % 2 ? 0.45f : 1.f));
        gfx::poly(m_main, pr.pos, star, pr.t * 90.f, 15.f * k, mix(c, sf::Color::Black, 0.3f), c);
        gfx::polyOutline(m_main, pr.pos, star, pr.t * 90.f, 15.f * k, 2.f, sf::Color::White);
    }

    // ---- loot boxes
    for (const auto& b : m_loot) {
        if (b.life < 3.f && std::fmod(b.t, 0.2f) < 0.1f) continue;
        float pulse = 0.5f + 0.5f * std::sin(b.t * 6.f);
        gfx::glow(m_fx, b.pos, 60.f + 10.f * pulse, sf::Color(255, 200, 60, u8(70 + 50 * pulse)));
        std::vector<sf::Vector2f> sq = {{1.f, 1.f}, {-1.f, 1.f}, {-1.f, -1.f}, {1.f, -1.f}};
        sf::Color body = b.flash > 0.f ? sf::Color::White : sf::Color(200, 140, 40);
        gfx::poly(m_main, b.pos, sq, b.rot, 17.f, body, sf::Color(255, 220, 110));
        gfx::polyOutline(m_main, b.pos, sq, b.rot, 17.f, 2.5f, sf::Color(255, 240, 180));
        gfx::line(m_main, b.pos + dir(b.rot + 45.f) * 24.f, b.pos - dir(b.rot + 45.f) * 24.f, 3.f, sf::Color(120, 70, 20));
        for (int i = 0; i < 3; i++) gfx::glow(m_fx, b.pos + dir(b.t * 200.f + i * 120.f) * 30.f, 6.f, hsv(b.t * 200.f + i * 120.f, 0.6f, 1.f));
    }

    // ---- pickups
    for (const auto& p : m_pickups) {
        if (p.life < 3.f && std::fmod(p.t, 0.2f) < 0.1f) continue;
        const auto& info = PICKUPS[static_cast<int>(p.kind)];
        sf::Color col = p.kind == PickKind::Chaos ? hsv(m_time * 400.f, 0.8f, 1.f) : info.col;
        std::vector<sf::Vector2f> hex;
        for (int i = 0; i < 6; i++) hex.push_back(dir(i * 60.f));
        float bob = 1.f + 0.1f * std::sin(p.t * 6.f);
        if (p.kind == PickKind::Health) {   // a white first-aid case with a green cross
            gfx::glow(m_fx, p.pos, 34.f * bob, util::alpha(col, 60));
            gfx::rect(m_main, p.pos - sf::Vector2f{16.f, 12.f} * bob, sf::Vector2f{32.f, 24.f} * bob, sf::Color(20, 40, 25));
            gfx::rect(m_main, p.pos - sf::Vector2f{14.f, 10.f} * bob, sf::Vector2f{28.f, 20.f} * bob, sf::Color(225, 230, 225));
            gfx::rect(m_main, p.pos - sf::Vector2f{3.f, 7.f} * bob, sf::Vector2f{6.f, 14.f} * bob, sf::Color(40, 190, 90));
            gfx::rect(m_main, p.pos - sf::Vector2f{7.f, 3.f} * bob, sf::Vector2f{14.f, 6.f} * bob, sf::Color(40, 190, 90));
            gfx::rect(m_main, p.pos - sf::Vector2f{5.f, 15.f} * bob, sf::Vector2f{10.f, 4.f} * bob, sf::Color(150, 160, 150));
            continue;
        }
        gfx::glow(m_fx, p.pos, 38.f * bob, util::alpha(col, 70));
        gfx::poly(m_main, p.pos, hex, p.t * 60.f, 17.f * bob, sf::Color(15, 15, 25, 230), sf::Color(40, 40, 60, 230));
        gfx::polyOutline(m_main, p.pos, hex, p.t * 60.f, 17.f * bob, 2.5f, col);
    }

    // ---- UFOs
    for (const auto& u : m_ufos) {
        float k = u.small ? 0.7f : 1.f;
        float rx = 30.f * k, ry = 11.f * k;
        sf::Color body = u.flash > 0 ? sf::Color::White : sf::Color(70, 80, 95);
        gfx::glow(m_fx, u.pos, 60.f * k, sf::Color(120, 255, 120, 50));
        gfx::ellipse(m_main, u.pos - sf::Vector2f{0, ry * 0.8f}, rx * 0.45f, ry * 1.2f, sf::Color(120, 255, 200, 170));
        gfx::ellipse(m_main, u.pos, rx + 2.f, ry + 2.f, sf::Color(140, 255, 120));
        gfx::ellipse(m_main, u.pos, rx, ry, body);
        for (int i = 0; i < 5; i++) {
            sf::Vector2f lp = u.pos + sf::Vector2f{(i - 2) * rx * 0.35f, ry * 0.3f};
            gfx::glow(m_fx, lp, 6.f * k, hsv(m_time * 400.f + i * 72.f, 1.f, 1.f));
        }
    }

    // ---- boss
    if (m_boss) {
        const Boss& b = *m_boss;
        bool enraged = b.hp < b.maxHp * 0.5f;
        const Ship& tgt = nearestShip(b.pos);
        sf::Vector2f look = tgt.alive ? norm(tgt.pos - b.pos) : sf::Vector2f{0, 1};
        float shakeAmt = b.dying ? 4.f : 0.f;
        sf::Vector2f bp = b.pos + randDir() * frand(0, shakeAmt);
        switch (b.kind) {
            case BossKind::MotherRock: {
                sf::Color c = enraged ? sf::Color(130, 75, 70) : sf::Color(105, 100, 110);
                if (b.flash > 0) c = mix(c, sf::Color::White, 0.7f);
                if (b.chargeT > 0.f) gfx::glow(m_fx, bp, b.r * 1.8f, sf::Color(255, 40, 30, u8(90 + 80 * std::sin(m_time * 40))));
                gfx::glow(m_fx, bp, b.r * 1.7f, enraged ? sf::Color(255, 80, 40, 60) : sf::Color(160, 140, 255, 40));
                gfx::poly(m_main, bp, b.shape, b.t * 8.f, b.r, c, mix(c, sf::Color::White, 0.12f));
                gfx::polyOutline(m_main, bp, b.shape, b.t * 8.f, b.r, 4.f, mix(c, sf::Color::White, 0.4f));
                static const sf::Vector3f CR[] = {{0.45f, -0.55f, 0.14f}, {-0.6f, 0.35f, 0.12f}, {0.55f, 0.45f, 0.1f}, {-0.2f, -0.7f, 0.08f}};
                for (auto& cr : CR) {
                    sf::Vector2f off = dir(b.t * 8.f + angleOf({cr.x, cr.y})) * len({cr.x, cr.y}) * b.r;
                    gfx::circle(m_main, bp + off, cr.z * b.r, scale(c, 0.75f), 14);
                }
                for (int e = -1; e <= 1; e += 2) {
                    sf::Vector2f ep = bp + sf::Vector2f{e * b.r * 0.33f, -b.r * 0.18f};
                    gfx::ellipse(m_main, ep, b.r * 0.16f, b.r * 0.2f, sf::Color(250, 240, 230));
                    gfx::circle(m_main, ep + look * b.r * 0.07f, b.r * 0.08f, enraged ? sf::Color(220, 20, 20) : sf::Color(20, 20, 30), 14);
                    if (enraged) gfx::glow(m_fx, ep + look * b.r * 0.07f, b.r * 0.2f, sf::Color(255, 0, 0, 150));
                    float browTilt = enraged ? 0.16f : 0.06f;
                    gfx::line(m_main, ep + sf::Vector2f{-e * b.r * 0.18f, -b.r * (0.24f + browTilt)}, ep + sf::Vector2f{e * b.r * 0.18f, -b.r * (0.24f - browTilt)}, 9.f, sf::Color(40, 35, 40));
                }
                float mo = 0.04f + b.mouth * 0.16f + (enraged ? 0.04f : 0.f);
                gfx::ellipse(m_main, bp + sf::Vector2f{0, b.r * 0.38f}, b.r * 0.3f, b.r * mo, sf::Color(20, 5, 10));
                if (b.mouth > 0.1f || enraged) gfx::glow(m_fx, bp + sf::Vector2f{0, b.r * 0.38f}, b.r * 0.3f, sf::Color(255, 60, 20, 120));
                break;
            }
            case BossKind::Saucerzilla: {
                sf::Color body = b.flash > 0 ? sf::Color::White : enraged ? sf::Color(130, 70, 95) : sf::Color(100, 108, 140);
                gfx::glow(m_fx, bp, 240.f, enraged ? sf::Color(255, 60, 120, 50) : sf::Color(120, 255, 140, 45));
                gfx::ellipse(m_main, bp + sf::Vector2f{0, -30}, 78.f, 62.f, sf::Color(110, 230, 255, 120));
                sf::Vector2f eye = bp + sf::Vector2f{0, -46};
                bool blink = std::fmod(b.t, 3.2f) < 0.12f;
                gfx::circle(m_main, eye, 24.f, sf::Color(240, 255, 230), 24);
                if (!blink) {
                    gfx::circle(m_main, eye + look * 10.f, 11.f, enraged ? sf::Color(230, 20, 40) : sf::Color(40, 200, 80), 18);
                    gfx::circle(m_main, eye + look * 13.f, 5.f, sf::Color::Black, 12);
                } else gfx::line(m_main, eye - sf::Vector2f{24, 0}, eye + sf::Vector2f{24, 0}, 4.f, sf::Color(40, 60, 40));
                gfx::ellipse(m_main, bp + sf::Vector2f{0, 24}, 100.f, 24.f, sf::Color(45, 48, 62));
                gfx::ellipse(m_main, bp, 154.f, 46.f, enraged ? sf::Color(255, 80, 140) : sf::Color(140, 255, 120));
                gfx::ellipse(m_main, bp, 150.f, 42.f, body);
                gfx::ellipse(m_main, bp + sf::Vector2f{0, -6}, 120.f, 22.f, mix(body, sf::Color::White, 0.15f));
                for (int i = 0; i < 14; i++) {
                    float a = i * 360.f / 14 + b.t * 90.f;
                    sf::Vector2f lp = bp + sf::Vector2f{std::cos(rad(a)) * 138.f, std::sin(rad(a)) * 30.f + 8.f};
                    if (std::sin(rad(a)) > -0.2f) gfx::glow(m_fx, lp, 12.f, hsv(i * 26.f + m_time * 300.f, 1.f, 1.f));
                }
                sf::Vector2f o = bp + sf::Vector2f{0, 30};
                if (b.beamWarn > 0.f) {
                    float fl = std::fmod(m_time, 0.1f) < 0.05f ? 1.f : 0.4f;
                    gfx::line(m_fx, o, o + dir(b.beamAngle) * 1600.f, 2.f, sf::Color(255, 40, 40, u8(200 * fl)));
                    gfx::glow(m_fx, o, 40.f * (1.2f - b.beamWarn), sf::Color(255, 60, 60, 200));
                }
                if (b.beamOn > 0.f) {
                    sf::Vector2f e = o + dir(b.beamAngle) * 1600.f;
                    float w = 1.f + 0.15f * std::sin(m_time * 70.f);
                    gfx::line(m_fx, o, e, 64.f * w, sf::Color(255, 30, 60, 60));
                    gfx::line(m_fx, o, e, 30.f * w, sf::Color(255, 60, 90, 160));
                    gfx::line(m_fx, o, e, 10.f * w, sf::Color(255, 240, 240, 255));
                    gfx::glow(m_fx, o, 70.f, sf::Color(255, 120, 140, 220));
                }
                break;
            }
            case BossKind::RockWorm: {
                for (int i = static_cast<int>(b.segs.size()) - 1; i >= 0; i--) {
                    const auto& sg = b.segs[i];
                    sf::Color c = sg.flash > 0 ? sf::Color::White : enraged ? sf::Color(125, 85, 70) : sf::Color(110, 105, 100);
                    gfx::poly(m_main, sg.pos, b.shape, b.t * 40.f + i * 33.f, sg.r, c, mix(c, sf::Color::White, 0.15f));
                    gfx::polyOutline(m_main, sg.pos, b.shape, b.t * 40.f + i * 33.f, sg.r, 2.f, mix(c, sf::Color::White, 0.4f));
                    if (enraged) gfx::glow(m_fx, sg.pos, sg.r * 1.2f, sf::Color(255, 100, 40, 40));
                }
                sf::Color hc = b.flash > 0 ? sf::Color::White : sf::Color(140, 95, 85);
                float jaw = 25.f + b.mouth * 30.f + 8.f * std::sin(b.t * 10.f);
                for (int e = -1; e <= 1; e += 2)
                    gfx::line(m_main, bp + dir(b.heading + e * 40.f) * b.r * 0.6f, bp + dir(b.heading + e * (jaw * 0.3f)) * b.r * 1.7f, 8.f, sf::Color(220, 200, 170));
                gfx::glow(m_fx, bp, b.r * 2.2f, sf::Color(255, 120, 60, 60));
                gfx::poly(m_main, bp, b.shape, b.heading, b.r, hc, mix(hc, sf::Color::White, 0.2f));
                gfx::polyOutline(m_main, bp, b.shape, b.heading, b.r, 3.f, sf::Color(255, 150, 90));
                for (int e = -1; e <= 1; e += 2) {
                    sf::Vector2f ep = bp + dir(b.heading) * b.r * 0.3f + dir(b.heading + 90.f) * (e * b.r * 0.42f);
                    gfx::circle(m_main, ep, 7.f, sf::Color(255, 230, 60), 12);
                    gfx::glow(m_fx, ep, 18.f, sf::Color(255, 200, 40, 200));
                }
                break;
            }
            case BossKind::Dreadnought: case BossKind::Maw: case BossKind::Zeus: case BossKind::Baron: drawBossEx(b, bp, look, enraged); break;
            default: drawBoss3(b, bp, look, enraged); break;
        }
        drawBossShared(b);
    }

    // ---- ships (one solo, two in co-op)
    if (playing || (m_state == State::GameOver && m_stateT < 2.f))
    for (int p = 0; p < m_nPlayers; p++) {
        const Ship& s = m_ships[p];
        int skin = p == 0 ? m_save.skin : m_save.skin2;
        if (s.alive) {
            float a = 255.f;
            if (s.invuln > 0.f && m_odT <= 0.f) a = std::clamp(128.f + std::sin(s.invuln * 16.f) * 127.f, 30.f, 255.f);   // original blink
            sf::Color body = sf::Color::White;
            if (m_odT > 0.f) body = hsv(m_time * 720.f, 0.55f, 1.f);
            else if (m_megaT > 0.f) body = sf::Color(255, 180, 235);
            if (s.thrusting)
                for (int sgn = -1; sgn <= 1; sgn += 2) {
                    sf::Vector2f side = dir(s.angle + 90.f) * (s.r * 0.26f * sgn);
                    sf::Vector2f back = s.pos - dir(s.angle) * s.r * 0.9f + side, perp = dir(s.angle + 90.f) * s.r * 0.12f;
                    sf::Vector2f tip = back - dir(s.angle) * (s.r * 1.1f + frand(0, s.r * 0.8f));
                    sf::Color fc = util::alpha(skinFlame(m_time, skin), 230);
                    gfx::tri(m_shipFx, back + perp, back - perp, tip, fc, fc, sf::Color(255, 120, 40, 0));
                }
            if (m_megaT > 0.f) gfx::glow(m_shipFx, s.pos, s.r * 3.f, sf::Color(255, 80, 200, u8(60 + 40 * std::sin(m_time * 12))));
            if (m_odT > 0.f) gfx::glow(m_shipFx, s.pos, s.r * 4.f, hsv(m_time * 500.f, 1.f, 1.f, 90.f));
            if (m_godT > 0.f) {   // GOD MODE: golden halo and rays
                gfx::glow(m_shipFx, s.pos, s.r * 5.f, sf::Color(255, 220, 120, 90));
                for (int i = 0; i < 8; i++) {
                    float ang = m_time * 90.f + i * 45.f;
                    gfx::line(m_shipFx, s.pos + dir(ang) * s.r * 1.4f, s.pos + dir(ang) * s.r * (2.6f + 0.6f * std::sin(m_time * 10.f + i)), 3.f, sf::Color(255, 230, 150, 200), sf::Color(255, 200, 80, 0));
                }
                // the ship flashes through a palette, colour after colour, like an invincible 8-bit hero.
                // It speeds up in the last 3 seconds so you know it's about to run out.
                static const sf::Color GOD_PAL[6] = {{255, 80, 80}, {255, 190, 60}, {250, 250, 120}, {90, 240, 120}, {90, 200, 255}, {210, 120, 255}};
                float rate = m_set.calm || !m_set.flashes ? 3.f : m_godT < 3.f ? 20.f : 10.f;   // gentle in reduced flash mode
                body = GOD_PAL[static_cast<int>(m_time * rate + p * 3) % 6];
            }
            drawShipShape(m_shipMain, m_shipFx, s.pos, s.angle, s.r, body, a, skin);
            if (float sh = shieldOf(p); sh > 0.f && (sh > 3.f || std::fmod(sh, 0.25f) < 0.15f)) {
                float rr = s.r + 12.f + 2.f * std::sin(m_time * 8.f);
                gfx::ring(m_shipFx, s.pos, rr, 3.f, sf::Color(80, 255, 255, 190), 32);
                gfx::glow(m_shipFx, s.pos, rr * 1.4f, sf::Color(80, 255, 255, 35));
            }
            if (m_droneT > 0.f)
                for (int k = 0; k < 2; k++) {
                    sf::Vector2f dp = s.pos + dir(m_time * 160.f + k * 180.f) * (s.r + 38.f);
                    gfx::circle(m_shipMain, dp, 6.f, sf::Color(170, 255, 200), 12);
                    gfx::glow(m_shipFx, dp, 18.f, sf::Color(120, 255, 170, 120));
                }
            if (s.laserOn) {
                sf::Vector2f a0 = s.pos + dir(s.angle) * s.r * 1.35f;
                float w = 1.f + 0.25f * std::sin(m_time * 60.f);
                gfx::line(m_shipFx, a0, s.laserEnd, 26.f * w, sf::Color(255, 40, 80, 60));
                gfx::line(m_shipFx, a0, s.laserEnd, 11.f * w, sf::Color(255, 90, 130, 180));
                gfx::line(m_shipFx, a0, s.laserEnd, 3.5f, sf::Color(255, 255, 255, 255));
                gfx::glow(m_shipFx, a0, 30.f, sf::Color(255, 120, 160, 220));
            }
        } else if (s.explodeR > 0.f && s.explodeR < 90.f) {   // the original red explosion circle
            float k = s.explodeR / 90.f;
            gfx::circle(m_shipMain, s.pos, s.explodeR, sf::Color(255, 0, 0, u8(255 * (1 - k))), 32);
            gfx::glow(m_shipFx, s.pos, s.explodeR * 2.f, sf::Color(255, 60, 30, u8(160 * (1 - k))));
        }
    }

    // ---- singularities
    for (const auto& w : m_portals) {
        float k = std::min(1.f, (w.maxLife - w.life) * 8.f) * std::min(1.f, w.life * 2.5f);
        float base = w.exit ? 185.f : 285.f;
        gfx::glow(m_fx, w.pos, 90.f * k, hsv(base, 0.8f, 1.f, 80.f));
        for (int ring = 0; ring < 4; ring++) {
            float rr = (18.f + ring * 13.f) * k;
            float spin = m_time * (w.exit ? -400.f : 400.f) * (1.f + ring * 0.3f);
            for (int i = 0; i < 6; i++) {
                float a0 = spin + i * 60.f, a1 = a0 + 34.f;
                gfx::line(m_fx, w.pos + dir(a0) * rr, w.pos + dir(a1) * rr, 3.f, hsv(base + ring * 15.f, 0.7f, 1.f, 220.f * k));
            }
        }
        gfx::circle(m_main, w.pos, 14.f * k, sf::Color(0, 0, 0, u8(230 * k)), 20);
    }
    for (const auto& h : m_holes) {
        float k = std::min(1.f, (h.maxLife - h.life) * 4.f) * std::min(1.f, h.life * 2.f);
        gfx::glow(m_fx, h.pos, 150.f * k, sf::Color(150, 60, 255, 90));
        gfx::circle(m_main, h.pos, 24.f * k, sf::Color::Black, 24);
        gfx::ring(m_fx, h.pos, 26.f * k, 3.f, sf::Color(230, 160, 255), 24);
        for (int arm = 0; arm < 3; arm++)
            for (int i = 0; i < 16; i++) {
                float a0 = m_time * 300.f + arm * 120.f + i * 14.f, rr = 30.f + i * 6.f;
                gfx::line(m_fx, h.pos + dir(a0) * rr * k, h.pos + dir(a0 + 14.f) * (rr + 6.f) * k, 2.5f, sf::Color(200, 120, 255, u8(180 * (1 - i / 16.f))));
            }
    }

    // ---- bullets
    for (const auto& b : m_bullets) {
        switch (b.kind) {
            case BulletKind::Orb:
                gfx::glow(m_fx, b.pos, 34.f, sf::Color(190, 90, 255, 150));
                gfx::circle(m_main, b.pos, b.r, sf::Color(20, 0, 30), 16);
                gfx::ring(m_fx, b.pos, b.r, 2.f, sf::Color(230, 170, 255), 16);
                break;
            case BulletKind::Chunk:
                gfx::glow(m_fx, b.pos, b.r * 3.5f, sf::Color(255, 120, 40, 90));
                gfx::circle(m_main, b.pos, b.r, sf::Color(170, 140, 120), 8);
                break;
            case BulletKind::Enemy:
                gfx::glow(m_fx, b.pos, b.r * 4.f, util::alpha(b.col, 130));
                gfx::circle(m_fx, b.pos, b.r, sf::Color(255, 220, 255), 10);
                break;
            default:
                if (b.pierce >= 50) {   // RAILSTORM slug: a long cyan beam with a white-hot core
                    sf::Vector2f tail = b.pos - b.vel * 0.07f;
                    gfx::line(m_fx, tail, b.pos, 9.f, sf::Color(40, 160, 255, 0), sf::Color(60, 190, 255, 140));
                    gfx::line(m_fx, tail, b.pos, 3.f, sf::Color(150, 240, 255, 0), sf::Color(235, 250, 255));
                    gfx::glow(m_fx, b.pos, 16.f, sf::Color(120, 220, 255, 150), 12);
                    break;
                }
                gfx::glow(m_fx, b.pos, b.r * 4.f, util::alpha(b.col, 110), 12);
                gfx::line(m_fx, b.pos - b.vel * 0.03f, b.pos, b.r * 1.6f, util::alpha(b.col, 0), b.col);
                gfx::circle(m_fx, b.pos, b.r, mix(b.col, sf::Color::White, 0.6f), 10);
        }
    }

    drawEvolutions();
    drawTractors();

    // ---- bomb shockwave
    if (m_bombWave >= 0.f) {
        float k = m_bombWave / 1600.f;
        gfx::ring(m_fx, m_bombPos, m_bombWave, 40.f * (1 - k) + 4.f, sf::Color(255, 255, 255, u8(220 * (1 - k))), 64);
        gfx::ring(m_fx, m_bombPos, m_bombWave * 0.85f, 20.f, sf::Color(255, 140, 40, u8(160 * (1 - k))), 64);
    }

    // ---- particles
    for (const auto& p : m_parts) {
        float k = p.life / p.maxLife;
        switch (p.type) {
            case PType::Spark:
                gfx::line(m_fx, p.pos - p.vel * 0.035f, p.pos, p.size, util::alpha(p.col, 0), util::alpha(p.col, 255 * k));
                break;
            case PType::Glow:
                gfx::glow(m_fx, p.pos, p.size * 3.f, util::alpha(p.col, p.col.a * k), 10);
                break;
            case PType::Ring: {
                float e = 1.f - k;
                float r = p.size * (1.f - (1.f - e) * (1.f - e) * (1.f - e));
                gfx::ring(m_fx, p.pos, r, 2.f + 8.f * k, util::alpha(p.col, 255 * k), 40);
                break;
            }
            case PType::Debris: {
                float a = std::min(1.f, k * 3.f);
                sf::Vector2f a0 = p.pos + dir(p.rot) * p.size, a1 = p.pos + dir(p.rot + 130) * p.size * 0.8f, a2 = p.pos + dir(p.rot + 250) * p.size * 0.9f;
                gfx::tri(m_main, a0, a1, a2, util::alpha(p.col, 255 * a));
                break;
            }
            case PType::Smoke:
                gfx::circle(p.additive ? m_fx : m_main, p.pos, p.size * (1.3f - 0.3f * k), util::alpha(p.col, p.col.a * k), 16);
                break;
        }
    }

    sf::RenderStates add;
    add.blendMode = sf::BlendAdd;
    for (std::size_t v = 0; v < m_bg.getVertexCount(); v++) m_bg[v].color.a = static_cast<std::uint8_t>(m_bg[v].color.a * (0.3f + 0.7f * m_fxK));
    m_scene.draw(m_bg, add);
    m_scene.draw(m_main);

    // ---- LIGHTS OUT: everything outside a bubble around the ship goes black (glows still shine through)
    if (has(Mutator::LightsOut) && playing) {
        gfx::VA dark{sf::PrimitiveType::Triangles};
        sf::Vector2f c = focusPos();
        float R = 210.f + (m_odT > 0.f ? 200.f : 0.f);
        if (m_nPlayers == 2 && m_ships[0].alive && m_ships[1].alive) R += 0.5f * len(m_ships[0].pos - m_ships[1].pos);   // one bubble that covers both pilots
        sf::Color clear(0, 0, 0, 0), black(0, 0, 0, 250);
        for (int i = 0; i < 40; i++) {
            float a0 = i * 9.f, a1 = a0 + 9.f;
            gfx::tri(dark, c, c + dir(a0) * R, c + dir(a1) * R, clear, black, black);
            gfx::quad(dark, c + dir(a0) * R, c + dir(a0) * 3000.f, c + dir(a1) * 3000.f, c + dir(a1) * R, black);
        }
        m_scene.draw(dark);
    }
    // Pull the lights back: a bit always, more when the screen is busy, a lot in reduced flash mode.
    {
        float busy = static_cast<float>(m_rocks.size() + m_bullets.size() + m_ufos.size()) + m_parts.size() / 25.f;
        float k = 0.8f - 0.35f * std::clamp((busy - 50.f) / 150.f, 0.f, 1.f);
        if (m_set.calm) k = 0.4f;
        m_fxK += (k - m_fxK) * 0.05f;   // ease, so it never pops
        for (std::size_t v = 0; v < m_fx.getVertexCount(); v++) {
            sf::Color& c = m_fx[v].color;
            if (m_set.calm) {   // and calm the colors: pull them toward their own brightness
                std::uint8_t l = static_cast<std::uint8_t>((c.r * 3 + c.g * 5 + c.b * 2) / 10);
                c.r = static_cast<std::uint8_t>((c.r + 2 * l) / 3); c.g = static_cast<std::uint8_t>((c.g + 2 * l) / 3); c.b = static_cast<std::uint8_t>((c.b + 2 * l) / 3);
            }
            c.a = static_cast<std::uint8_t>(c.a * m_fxK);
        }
    }
    m_scene.draw(m_fx, add);

    // ---- the pilots, on top of all of that: a dark backing so they never get lost in the glow,
    // a thin marker ring, then the ship itself
    if (m_shipMain.getVertexCount() > 0) {
        gfx::VA back{sf::PrimitiveType::Triangles};
        for (int p = 0; p < m_nPlayers; p++) {
            const Ship& s = m_ships[p];
            if (!s.alive) continue;
            for (int i = 0; i < 4; i++) gfx::circle(back, s.pos, s.r * (2.4f - i * 0.35f), sf::Color(0, 0, 10, 45), 24);
            sf::Color mark = m_nPlayers == 2 ? (p == 0 ? sf::Color(120, 220, 255, 150) : sf::Color(255, 160, 220, 150)) : sf::Color(255, 255, 255, 110);
            gfx::ring(back, s.pos, s.r * 2.2f, 1.5f, mark, 32);
        }
        m_scene.draw(back);
        m_scene.draw(m_shipFx, add);
        m_scene.draw(m_shipMain);
    }

    // ---- text in the world: pickup letters and score popups
    static const char* PRIZE_NAMES[] = {"SHARDS", "2X DROP", "BOMBS", "CHARGE", "SHIELD", "1UP", "GOD MODE", "WINGMAN", "ANTIMATTER"};
    for (const auto& pr : m_prizes) {
        if (pr.life < 3.f && std::fmod(pr.t, 0.2f) < 0.1f) continue;
        text(PRIZE_NAMES[static_cast<int>(pr.kind)], pr.pos + sf::Vector2f{0.f, 30.f}, 8, sf::Color::White, 0.5f, 2.f);
    }
    if (m_ghostT > 0.f && m_ships[GHOST].alive && playing)
        text("CPU", m_ships[GHOST].pos + sf::Vector2f{0.f, -m_ships[GHOST].r - 18.f}, 8, sf::Color(140, 220, 255), 0.5f, 2.f);
    for (const auto& p : m_pickups) {
        if (p.life < 3.f && std::fmod(p.t, 0.2f) < 0.1f) continue;
        const auto& info = PICKUPS[static_cast<int>(p.kind)];
        if (p.kind == PickKind::Health) continue;
        text(info.letter, p.pos + sf::Vector2f{1, 1}, 12, sf::Color::White, 0.5f);
    }
    for (const auto& p : m_popups) {
        float k = p.life / p.maxLife;
        float a = std::min(1.f, k * 2.5f);
        text(p.text, p.pos, p.size, util::alpha(p.col, 255 * a), 0.5f, 2.f);
    }
}

// ======================================================================= HUD

void Game::drawHud() {
    // ---- shapes first
    for (int i = 0; i < (versus() ? 0 : std::min(m_lives, 10)); i++) drawShipShape(m_top, m_top, {32.f + i * 26.f, 102.f}, -90.f, 8.f, sf::Color::White, 255.f);
    for (int i = 0; i < (versus() ? 0 : m_armor); i++) {   // HULL PLATING armor pips after the lives
        sf::Vector2f c{32.f + std::min(m_lives, 10) * 26.f + 8.f + i * 18.f, 102.f};
        gfx::poly(m_top, c, {{0.f, -1.f}, {0.9f, -0.5f}, {0.9f, 0.4f}, {0.f, 1.f}, {-0.9f, 0.4f}, {-0.9f, -0.5f}}, 0.f, 7.f, sf::Color(255, 190, 90), sf::Color(200, 120, 40));
    }
    for (int i = 0; i < m_bombs; i++) {
        sf::Vector2f c{32.f + i * 26.f, 128.f};
        gfx::circle(m_top, c, 8.f, sf::Color(255, 110, 40), 16);
        gfx::line(m_top, c + sf::Vector2f{4, -6}, c + sf::Vector2f{8, -12}, 2.f, sf::Color(255, 230, 150));
    }

    // combo timer
    int mult = std::min(16, 1 + m_combo / 5);
    if (m_combo >= 2) {
        gfx::rect(m_top, {W - 204.f, 140.f}, {180.f, 6.f}, sf::Color(40, 40, 50));
        float ck = std::min(1.f, m_comboT / COMBO_WINDOW);
        gfx::rect(m_top, {W - 24.f - 180.f * ck, 140.f}, {180.f * ck, 6.f}, hsv(m_time * 300.f, 0.8f, 1.f));
    }
    // boss bar
    if (m_boss) {
        const Boss& b = *m_boss;
        float k = b.hp / b.maxHp;
        float shown = std::min(1.f, b.enter * 1.2f);
        gfx::rect(m_top, {W / 2 - 302.f, 46.f}, {604.f, 16.f}, sf::Color(0, 0, 0, 200));
        gfx::rect(m_top, {W / 2 - 300.f, 48.f}, {600.f * shown, 12.f}, sf::Color(50, 20, 25));
        bool enr = k < 0.5f;
        sf::Color bc = enr && std::fmod(m_time, 0.3f) < 0.15f ? sf::Color(255, 220, 60) : sf::Color(255, 40, 60);
        gfx::rect(m_top, {W / 2 - 300.f, 48.f}, {600.f * k * shown, 12.f}, bc);
    }
    // boss warning stripes
    if (false) {
        float off = std::fmod(m_time * 120.f, 60.f);
        for (float y : {H * 0.5f - 110.f, H * 0.5f + 80.f})
            for (int i = -2; i < 26; i++) {
                float x = i * 60.f + off;
                gfx::quad(m_top, {x, y}, {x + 30, y}, {x + 50, y + 30}, {x + 20, y + 30}, sf::Color(255, 200, 0, 200));
            }
        gfx::rect(m_top, {0, 0}, {W, H}, sf::Color(255, 0, 0, u8(30 + 30 * std::sin(m_time * 10.f))));
    }
    m_scene.draw(m_top);
    m_top.clear();

    // ---- text
    const sf::Color dim(150, 150, 170);
    if (versus()) drawVersusHud();
    if (gameplayCheats() && !m_demo) text("CHEATS ON - NO HIGH SCORES", {W / 2, H - 100.f}, 8, sf::Color(255, 110, 100, 170), 0.5f, 2.f);
    // arcade-style score: a blinking 1UP, and the score padded with dim leading zeros
    long hi = std::max(m_score, m_scores.empty() ? 0L : m_scores.front().score);
    if (!versus() && (m_demo || std::fmod(m_time, 1.f) < 0.65f)) text(m_nPlayers == 2 ? "1UP+2UP" : "1UP", {24.f, 24.f}, 10, sf::Color(235, 80, 70), 0.f, 2.f);
    if (!versus()) {
        std::string digits = std::to_string(std::max(0L, m_score));
        size_t pad = digits.size() < 7 ? 7 - digits.size() : 0;
        if (pad) text(std::string(pad, '0'), {24.f, 50.f}, 24, sf::Color(70, 66, 96), 0.f, 3.f);
        text(digits, {24.f + 24.f * pad, 50.f}, 24, sf::Color::White, 0.f, 3.f);
    }
    if (!versus()) text("HI " + std::to_string(hi), {24.f, 76.f}, 10, sf::Color(255, 200, 60), 0.f, 2.f);
    if (!m_demo) {
        gfx::VA icon{sf::PrimitiveType::Triangles};
        gfx::poly(icon, {30.f, 152.f}, {{1.f, 0.f}, {0.f, 0.6f}, {-1.f, 0.f}, {0.f, -0.6f}}, 90.f, 7.f, sf::Color(120, 230, 255), sf::Color::White);
        m_scene.draw(icon);
        text(std::to_string(m_runShards), {42.f, 152.f}, 10, sf::Color(150, 235, 255), 0.f, 2.f);
    }

    text((m_mode == Mode::BossRush ? "BOSS " : "WAVE ") + std::to_string(m_wave), {W - 24.f, 30.f}, 20, sf::Color::White, 1.f, 3.f);
    {
        float my = 58.f;
        for (int i = 1; i < static_cast<int>(Mutator::COUNT); i++) {
            if (!has(static_cast<Mutator>(i))) continue;
            sf::Color mc = i == static_cast<int>(Mutator::Disco) ? hsv(m_time * 300.f, 0.7f, 1.f) : MUTATORS[i].col;
            text(MUTATORS[i].name, {W - 24.f, my}, 10, mc, 1.f, 2.f);
            my += 16.f;
        }
    }
    if (m_mode != Mode::Arcade) text(MODES[static_cast<int>(m_mode)].name, {W / 2, 12.f}, 8, sf::Color(255, 200, 60), 0.5f, 2.f);
    if (m_nPlayers == 2)
        for (int p = 0; p < 2; p++) {
            const Ship& sp = m_ships[p];
            if (sp.alive) text(p == 0 ? "P1" : "P2", sp.pos + sf::Vector2f{0.f, -sp.r - 18.f}, 8, p == 0 ? sf::Color(120, 200, 255) : sf::Color(255, 170, 80), 0.5f, 2.f);
        }
    float comboY = 100.f + std::max(0, std::popcount(m_muts) - 1) * 16.f;
    if (m_combo >= 2) {
        sf::Color cc = mult >= 8 ? hsv(m_time * 400.f, 0.8f, 1.f) : mult >= 4 ? sf::Color(255, 160, 40) : sf::Color(255, 240, 120);
        unsigned sz = 24 + std::min(mult, 8) * 2;
        text("x" + std::to_string(mult), {W - 24.f, comboY}, sz, cc, 1.f, 3.f);
        text(std::to_string(m_combo) + " COMBO", {W - 24.f, comboY + 28.f}, 10, sf::Color::White, 1.f, 2.f);
    }

    float by = H - 84.f;
    auto buff = [&](const char* name, float t, sf::Color c) {
        if (t <= 0.f) return;
        text(std::string(name) + " " + std::to_string(static_cast<int>(std::ceil(t))), {24.f, by}, 10, c, 0.f, 2.f);
        by -= 20.f;
    };
    if (!versus()) buff("SHIELD", m_shieldT, sf::Color(80, 255, 255));
    buff("TIME WARP", m_warpT, sf::Color(130, 160, 255));
    buff("MEGA SHIP", m_megaT, sf::Color(255, 120, 220));
    buff("DRONES", m_droneT, sf::Color(170, 255, 200));
    buff("GOD MODE", m_godT, hsv(m_time * 300.f, 0.4f, 1.f));
    buff("WINGMAN", m_ghostT, sf::Color(140, 220, 255));

    if (m_boss) text(m_boss->name, {W / 2, 30.f}, 12, sf::Color(255, 120, 120), 0.5f, 2.f);
    drawBossBubble();

    if (m_demo && std::fmod(m_time, 1.f) < 0.6f) text("DEMO - PRESS ANY KEY", {W / 2, 96.f}, 14, sf::Color(255, 140, 0), 0.5f, 2.f);

    // banners
    float dur = m_phase == Phase::Clear ? (m_set.tally || m_chalWave ? 2.6f : 1.6f) : 2.4f;
    if (m_phase == Phase::Clear && m_set.tally && !m_chalWave && m_phaseT < dur) drawTally(dur);
    else if (m_phase != Phase::Active && m_phase != Phase::BossIntro && m_phaseT < dur) {
        float in = std::min(1.f, m_phaseT * 4.f), out = std::min(1.f, (dur - m_phaseT) * 3.f);
        float a = 255.f * std::min(in, out);
        unsigned size = static_cast<unsigned>(48 + (1.f - in) * 40);
        sf::Color c = sf::Color::White;
        if (m_phase == Phase::BossIntro) c = std::fmod(m_time, 0.3f) < 0.15f ? sf::Color(255, 40, 40) : sf::Color(255, 220, 0);
        if (m_phase == Phase::Clear) c = sf::Color(120, 255, 120);
        text(m_banner, {W / 2, H / 2 - 30.f}, size, util::alpha(c, a), 0.5f, 4.f);
        if (!m_subBanner.empty()) {
            int first = 0;
            for (int i = 1; i < static_cast<int>(Mutator::COUNT) && !first; i++) if (has(static_cast<Mutator>(i))) first = i;
            sf::Color sc = first && m_phase == Phase::Intro ? MUTATORS[first].col : sf::Color(255, 220, 120);
            text(m_subBanner, {W / 2, H / 2 + 30.f}, 20, util::alpha(sc, a), 0.5f, 3.f);
            if (first && m_phase == Phase::Intro) {
                float dy = 62.f;
                for (int i = 1; i < static_cast<int>(Mutator::COUNT); i++)
                    if (has(static_cast<Mutator>(i))) { text(MUTATORS[i].desc, {W / 2, H / 2 + dy}, 10, util::alpha(sf::Color::White, a), 0.5f, 2.f); dy += 22.f; }
            }
        }
    }
    if (m_shoutT > 0.f) {
        float k = m_shoutT / 1.8f;
        unsigned size = static_cast<unsigned>(30 + std::max(0.f, k - 0.85f) * 200.f);
        float a = std::min(1.f, m_shoutT * 3.f) * 255.f;
        text(m_shout, {W / 2, H * 0.26f}, size, util::alpha(hsv(m_time * 500.f, 0.6f, 1.f), a), 0.5f, 4.f);
    }
    drawAlliesHud();
    drawQuestHud();
    drawVirusHud();
    drawTalk();
    drawHotbar();
    drawAdBreak();
    if (m_phase == Phase::BossIntro && m_boss && m_phaseT < BOSS_INTRO_TIME) drawBossCutscene();
}

// ======================================================================= hotbar + crosshair
// The ability bar along the bottom: what each button does right now, whether it's ready, and
// which key or controller button it's bound to (follows whichever device you used last).

void Game::drawHotbar() {
    if (m_demo) return;
    const Ship& s = m_ships[0];
    const int tractorLvl = up(Upg::Tractor);
    const int nSlots = tractorLvl > 0 ? 6 : 5;
    const float S = 72.f, gap = 14.f, x0 = (W - (nSlots * S + (nSlots - 1) * gap)) / 2.f, y = H - S - 14.f;
    bool worm = m_save.wormhole >= 1;
    float dashMax = DASH_COOLDOWN * (1.f - 0.25f * up(Upg::DashCoils)) * m_perks.dashCd;
    float hyperMax = worm ? (m_save.wormhole >= 2 ? 2.5f : 4.f) : HYPER_COOLDOWN;
    enum Icon { I_FIRE, I_DASH, I_BOMB, I_OD, I_HYPER, I_TRACTOR };
    struct Slot { Icon icon; std::string info; float fill; bool ready; sf::Color col; Act act; };
    sf::Color rainbow = hsv(m_time * 400.f, 0.7f, 1.f);
    bool rail = m_weapon == Weapon::Blaster && hasEvo(Evo::Railstorm);
    static const char* SHORT_WEAPON[] = {"", "SPREAD", "RAPID", "LASER", "HOMING", "RICOCHET", "BLACK HOLE", "CHAOS"};   // fits a box
    Slot slots[6] = {
        {I_FIRE, rail ? "RAILSTORM" : SHORT_WEAPON[static_cast<int>(m_weapon)],
         m_weapon != Weapon::Blaster && m_weaponT > 0.f ? m_weaponT / (WEAPON_TIME * m_perks.powerTime) : 1.f, true,
         m_weapon == Weapon::Chaos ? rainbow : rail ? EVOS[0].col : sf::Color(255, 220, 120), Act::Fire},
        {I_DASH, hasEvo(Evo::CometDrive) ? "COMET" : "", 1.f - s.dashCd / std::max(0.01f, dashMax), s.dashCd <= 0.f, sf::Color(120, 200, 255), Act::Dash},
        {I_BOMB, "x" + std::to_string(m_bombs), m_bombs > 0 ? 1.f : 0.f, m_bombs > 0, sf::Color(255, 130, 60), Act::Bomb},
        {I_OD, m_odT > 0.f ? "ACTIVE" : m_meter >= 1.f ? "READY" : std::to_string(static_cast<int>(m_meter * 100.f)) + "%",
         m_odT > 0.f ? m_odT / OVERDRIVE_TIME : m_meter, m_meter >= 1.f || m_odT > 0.f, m_meter >= 1.f || m_odT > 0.f ? rainbow : sf::Color(255, 180, 40), Act::Overdrive},
        {I_HYPER, worm ? "WORMHOLE" : "", 1.f - s.hyperCd / std::max(0.01f, hyperMax), s.hyperCd <= 0.f,
         worm ? sf::Color(200, 140, 255) : sf::Color(150, 220, 255), Act::Hyper},
        {I_TRACTOR, m_tractor[0].active ? "HOLD" : "", 1.f - s.tractorCd / tractorCooldown(std::max(1, tractorLvl)),
         s.tractorCd <= 0.f && !m_tractor[0].active, sf::Color(140, 255, 200), Act::Tractor},
    };
    struct Label { std::string s; sf::Vector2f p; unsigned size; sf::Color col; };
    std::vector<Label> labels;
    gfx::VA va{sf::PrimitiveType::Triangles};
    auto arc = [&](sf::Vector2f c, float r, float a0, float a1, float th, sf::Color col) {
        const int n = 14;
        for (int k = 0; k < n; k++)
            gfx::line(va, c + dir(a0 + (a1 - a0) * k / n) * r, c + dir(a0 + (a1 - a0) * (k + 1) / n) * r, th, col);
    };
    // One simple, readable picture per action. dir() is degrees, 0 = right, 90 = down.
    auto icon = [&](Icon ic, sf::Vector2f c, sf::Color col) {
        sf::Color hi = mix(col, sf::Color::White, 0.45f);
        switch (ic) {
            case I_FIRE:   // crosshair
                gfx::ring(va, c, 13.f, 3.f, col, 28);
                for (int k = 0; k < 4; k++) gfx::line(va, c + dir(k * 90.f) * 6.f, c + dir(k * 90.f) * 19.f, 3.f, col);
                gfx::circle(va, c, 2.5f, hi, 10);
                break;
            case I_DASH:   // double chevron + speed lines
                for (int k = 0; k < 2; k++) {
                    float x = c.x - 6.f + k * 12.f;
                    gfx::line(va, {x - 7.f, c.y - 12.f}, {x + 4.f, c.y}, 4.f, k ? hi : col);
                    gfx::line(va, {x + 4.f, c.y}, {x - 7.f, c.y + 12.f}, 4.f, k ? hi : col);
                }
                for (int k = -1; k <= 1; k++) gfx::line(va, {c.x - 22.f, c.y + k * 7.f}, {c.x - 14.f, c.y + k * 7.f}, 2.f, util::alpha(col, 150));
                break;
            case I_BOMB:   // round bomb, cap, fuse, spark
                gfx::circle(va, c + sf::Vector2f{-3.f, 4.f}, 12.f, col, 24);
                gfx::circle(va, c + sf::Vector2f{-7.f, 0.f}, 3.5f, util::alpha(hi, 200), 10);
                gfx::rect(va, c + sf::Vector2f{1.f, -13.f}, {7.f, 6.f}, hi);
                gfx::line(va, c + sf::Vector2f{5.f, -13.f}, c + sf::Vector2f{10.f, -19.f}, 2.f, hi);
                gfx::circle(va, c + sf::Vector2f{12.f, -20.f}, 3.f + std::sin(m_time * 18.f), sf::Color(255, 240, 160), 8);
                break;
            case I_OD:   // lightning bolt
                gfx::poly(va, c, {{3.f, -18.f}, {-10.f, 3.f}, {-1.f, 3.f}, {-4.f, 18.f}, {10.f, -4.f}, {1.f, -4.f}}, 0.f, 1.f, col, hi);
                break;
            case I_HYPER:   // spiral warp
                for (int k = 0; k < 40; k++) {
                    float t0 = k / 40.f, t1 = (k + 1) / 40.f;
                    float r0 = 2.f + t0 * 15.f, r1 = 2.f + t1 * 15.f, ang = m_time * 120.f;
                    gfx::line(va, c + dir(ang + t0 * 760.f) * r0, c + dir(ang + t1 * 760.f) * r1, 2.6f, mix(hi, col, t0));
                }
                break;
            case I_TRACTOR:   // horseshoe magnet, opening upward, with pull lines
                arc(c + sf::Vector2f{0.f, 2.f}, 10.f, 0.f, 180.f, 7.f, col);
                gfx::rect(va, c + sf::Vector2f{-13.5f, -12.f}, {7.f, 14.f}, col);
                gfx::rect(va, c + sf::Vector2f{6.5f, -12.f}, {7.f, 14.f}, col);
                gfx::rect(va, c + sf::Vector2f{-13.5f, -16.f}, {7.f, 5.f}, hi);
                gfx::rect(va, c + sf::Vector2f{6.5f, -16.f}, {7.f, 5.f}, hi);
                for (int k = -1; k <= 1; k++) gfx::line(va, c + sf::Vector2f{k * 5.f, -20.f}, c + sf::Vector2f{k * 5.f, -24.f}, 2.f, util::alpha(hi, 160));
                break;
        }
    };
    // The bound input, drawn as what's printed on it: PlayStation shapes, coloured Xbox letters,
    // shoulder/trigger tags, a mouse for click, or a keycap for keyboard keys.
    auto badge = [&](Act a, sf::Vector2f c) {
        const int i = static_cast<int>(a);
        if (m_padLast) {
            int in = m_set.pads[i];
            if (in >= PAD_SOUTH && in <= PAD_NORTH) {
                gfx::circle(va, c, 12.f, sf::Color(20, 20, 30), 24);
                gfx::ring(va, c, 12.f, 2.f, sf::Color(200, 200, 215), 24);
                if (m_padSony) {
                    switch (in) {
                        case PAD_SOUTH: {   // cross
                            sf::Color k(120, 170, 255);
                            gfx::line(va, c + sf::Vector2f{-5.5f, -5.5f}, c + sf::Vector2f{5.5f, 5.5f}, 2.6f, k);
                            gfx::line(va, c + sf::Vector2f{-5.5f, 5.5f}, c + sf::Vector2f{5.5f, -5.5f}, 2.6f, k);
                            break;
                        }
                        case PAD_EAST: gfx::ring(va, c, 6.f, 2.4f, sf::Color(255, 100, 110), 20); break;   // circle
                        case PAD_WEST: {   // square
                            sf::Color k(245, 130, 210);
                            gfx::line(va, c + sf::Vector2f{-5.5f, -5.5f}, c + sf::Vector2f{5.5f, -5.5f}, 2.4f, k);
                            gfx::line(va, c + sf::Vector2f{5.5f, -5.5f}, c + sf::Vector2f{5.5f, 5.5f}, 2.4f, k);
                            gfx::line(va, c + sf::Vector2f{5.5f, 5.5f}, c + sf::Vector2f{-5.5f, 5.5f}, 2.4f, k);
                            gfx::line(va, c + sf::Vector2f{-5.5f, 5.5f}, c + sf::Vector2f{-5.5f, -5.5f}, 2.4f, k);
                            break;
                        }
                        default: {   // triangle
                            sf::Color k(90, 220, 170);
                            sf::Vector2f t{c.x, c.y - 6.5f}, l{c.x - 6.5f, c.y + 5.f}, r{c.x + 6.5f, c.y + 5.f};
                            gfx::line(va, t, l, 2.4f, k); gfx::line(va, l, r, 2.4f, k); gfx::line(va, r, t, 2.4f, k);
                            break;
                        }
                    }
                } else {
                    static const sf::Color XC[4] = {{90, 200, 90}, {230, 80, 80}, {80, 140, 240}, {240, 200, 60}};
                    gfx::circle(va, c, 10.f, XC[in - PAD_SOUTH], 24);
                    labels.push_back({PAD_NAMES_XBOX[in], c + sf::Vector2f{0.5f, 0.5f}, 8, sf::Color(15, 15, 25)});
                }
                return;
            }
            std::string n = padName(in);
            if (in >= PAD_DUP && in <= PAD_DRIGHT) n = n.substr(2);   // "UP", "DOWN"...
            float w = 12.f + n.size() * 7.f;
            gfx::rect(va, c - sf::Vector2f{w / 2.f, 9.f}, {w, 18.f}, sf::Color(200, 200, 215));
            gfx::rect(va, c - sf::Vector2f{w / 2.f - 2.f, 7.f}, {w - 4.f, 14.f}, sf::Color(20, 20, 30));
            labels.push_back({n, c + sf::Vector2f{0.5f, 0.5f}, 7, sf::Color(230, 230, 240)});
            return;
        }
        if (a == Act::Fire && m_set.mouseAim && m_mouseAimOn) {   // mouse, left button lit
            gfx::rect(va, c - sf::Vector2f{8.f, 11.f}, {16.f, 22.f}, sf::Color(230, 230, 240));
            gfx::rect(va, c - sf::Vector2f{6.f, 9.f}, {5.5f, 7.f}, sf::Color(255, 120, 60));
            gfx::line(va, c + sf::Vector2f{0.f, -11.f}, c + sf::Vector2f{0.f, -1.f}, 1.5f, sf::Color(20, 20, 30));
            gfx::line(va, c + sf::Vector2f{-8.f, -1.f}, c + sf::Vector2f{8.f, -1.f}, 1.5f, sf::Color(20, 20, 30));
            return;
        }
        std::string n = keyName(m_set.keys[i]);
        float w = std::max(20.f, 10.f + n.size() * 7.f);
        gfx::rect(va, c - sf::Vector2f{w / 2.f, 9.f}, {w, 18.f}, sf::Color(230, 230, 240));
        gfx::rect(va, c + sf::Vector2f{-w / 2.f, 6.f}, {w, 3.f}, sf::Color(150, 150, 170));   // keycap lip
        labels.push_back({n, c + sf::Vector2f{0.5f, -0.5f}, 7, sf::Color(15, 15, 25)});
    };
    for (int i = 0; i < nSlots; i++) {
        const Slot& sl = slots[i];
        sf::Vector2f p{x0 + i * (S + gap), y};
        sf::Color frame = sl.ready ? util::alpha(sl.col, 210) : sf::Color(60, 60, 80, 200);
        gfx::rect(va, p - sf::Vector2f{2, 2}, {S + 4.f, S + 4.f}, frame);
        gfx::rect(va, p, {S, S}, sf::Color(10, 10, 22, 230));
        float f = std::clamp(sl.fill, 0.f, 1.f);
        if (!sl.ready && f < 1.f)   // recharge: the box fills up from the bottom
            gfx::rect(va, {p.x, p.y + S * (1.f - f)}, {S, S * f}, util::alpha(sl.col, 45));
        gfx::rect(va, p + sf::Vector2f{0.f, S - 5.f}, {S * f, 5.f}, util::alpha(sl.col, sl.ready ? 255 : 140));
        icon(sl.icon, p + sf::Vector2f{S / 2.f, sl.info.empty() ? S / 2.f + 5.f : S / 2.f + 1.f}, sl.ready ? sl.col : sf::Color(110, 110, 130));
        if (!sl.info.empty()) {
            labels.push_back({sl.info, {p.x + S / 2.f, p.y + S - 13.f}, sl.info.size() > 9 ? 6u : 7u, util::alpha(sl.col, sl.ready ? 255 : 170)});
        }
        badge(sl.act, {p.x + S / 2.f, p.y});   // sits on the top edge
    }
    m_scene.draw(va);
    for (const auto& l : labels) text(l.s, l.p, l.size, l.col, 0.5f, 0.f);
}

void Game::drawCrosshair() {
    if (!m_set.mouseAim || m_demo || m_padLast) return;
    sf::Vector2f c = m_window.mapPixelToCoords(sf::Mouse::getPosition(m_window), m_letterbox);
    if (c.x < 0 || c.y < 0 || c.x > W || c.y > H) return;
    gfx::VA va{sf::PrimitiveType::Triangles};
    sf::Color col = m_mouseAimOn ? sf::Color(255, 90, 90, 230) : sf::Color(200, 200, 220, 140);
    float r = 11.f + (sf::Mouse::isButtonPressed(sf::Mouse::Button::Left) ? -2.f : 0.f);
    gfx::ring(va, c, r, 2.f, col, 24);
    for (int i = 0; i < 4; i++) gfx::line(va, c + dir(i * 90.f) * (r - 4.f), c + dir(i * 90.f) * (r + 7.f), 2.f, col);
    gfx::circle(va, c, 1.8f, col, 8);
    m_scene.draw(va);
}

// ======================================================================= boss cutscene
// A ~5 second in-engine "cinematic" every time a boss arrives: letterbox bars, a warning
// sweep, the camera pushing in on the boss as it enters, and a name card that slams in.

float Game::cutsceneEnv() const {
    float t = m_phaseT;
    return std::clamp(std::min((t - 0.2f) / 0.8f, (BOSS_INTRO_TIME - 0.3f - t) / 0.6f), 0.f, 1.f);
}

void Game::drawBossCutscene() {
    const float T = BOSS_INTRO_TIME, t = m_phaseT;
    const Boss& b = *m_boss;
    const BossCard& card = BOSS_CARDS[static_cast<int>(b.kind)];
    auto ease = [](float x) { x = std::clamp(x, 0.f, 1.f); return 1.f - std::pow(1.f - x, 3.f); };

    // letterbox bars
    float bars = std::min(ease(t / 0.4f), ease((T - t) / 0.45f));
    float barH = 84.f * bars;
    // red alarm wash and hazard stripes for the first second or so
    float alarm = std::clamp(1.4f - t, 0.f, 1.f);
    if (alarm > 0.f) {
        gfx::rect(m_top, {0, 0}, {W, H}, sf::Color(255, 0, 0, u8(alarm * (40 + 30 * std::sin(m_time * 14.f)))));
        float off = std::fmod(m_time * 300.f, 60.f);
        for (float y : {H * 0.5f - 120.f, H * 0.5f + 90.f})
            for (int i = -2; i < 26; i++) {
                float x = i * 60.f + (y < H / 2 ? off : -off);
                gfx::quad(m_top, {x, y}, {x + 30, y}, {x + 50, y + 30}, {x + 20, y + 30}, sf::Color(255, 200, 0, u8(210 * alarm)));
            }
    }
    gfx::rect(m_top, {0, 0}, {W, barH}, sf::Color::Black);
    gfx::rect(m_top, {0, H - barH}, {W, barH}, sf::Color::Black);

    // name card: slides in from the left at 1.3 s, leaves to the right near the end
    float in = ease((t - 1.3f) / 0.35f), out = ease((t - (T - 0.8f)) / 0.5f);
    float cx = -760.f + 840.f * in + 1500.f * out;
    float cy = H - 250.f;
    if (t > 1.3f) {
        gfx::rect(m_top, {cx - 20.f, cy - 4.f}, {760.f, 128.f}, util::alpha(card.col, 60));
        gfx::rect(m_top, {cx - 20.f, cy - 4.f}, {10.f, 128.f}, card.col);
        gfx::rect(m_top, {cx - 20.f, cy + 124.f}, {760.f * std::clamp((t - 1.5f) / 0.6f, 0.f, 1.f), 3.f}, card.col);
    }
    m_scene.draw(m_top);
    m_top.clear();

    if (alarm > 0.f && std::fmod(m_time, 0.3f) < 0.2f)
        text("WARNING", {W / 2, H / 2 - 16.f}, 64, util::alpha(sf::Color(255, 40, 40), 255 * alarm), 0.5f, 5.f);
    if (t > 1.3f) {
        int num = m_mode == Mode::BossRush ? m_wave : std::max(1, m_wave / 5);
        text("BOSS " + std::to_string(num) + (b.name.find(" MK") != std::string::npos ? "  -  ENRAGED REMATCH" : ""), {cx + 8.f, cy + 14.f}, 10, util::alpha(card.col, 255), 0.f, 2.f);
        float jitter = t < 1.6f ? frand(-4.f, 4.f) : 0.f;
        text(b.name, {cx + 6.f + jitter, cy + 54.f}, b.name.size() > 18 ? 34 : 40, sf::Color::White, 0.f, 4.f);
        size_t n = static_cast<size_t>(std::max(0.f, (t - 1.8f) * 30.f));   // typewriter tagline
        const char* tl = b.grudge ? "IT RAN AWAY LAST TIME. NOW IT HOLDS A GRUDGE." : card.tagline;
        std::string tag = std::string(tl).substr(0, std::min(n, std::strlen(tl)));
        text(tag, {cx + 8.f, cy + 100.f}, 12, sf::Color(230, 230, 240), 0.f, 2.f);
    }
    if (bars > 0.5f && t > 0.6f)
        text("ENTER TO SKIP", {W - 24.f, H - barH / 2.f}, 8, sf::Color(130, 130, 150), 1.f);
}

// ======================================================================= title

// Chunky pixel-art planet: the disc is built from square "pixels", lit from the top right and
// shaded in four tones with an ordered dither, like hand-drawn 8-bit sprite art. Bands run
// across it, and an optional ring is split so its back half passes behind the planet.
static void pixelPlanet(gfx::VA& va, sf::Vector2f c, float r, float px, sf::Color dark, sf::Color mid, sf::Color light,
                        float bands, float spin, sf::Color ringCol) {
    const float ringIn = 1.38f, ringOut = 1.95f, ringFlat = 0.26f;
    const bool ring = ringCol.a > 0;
    const float bayer[4] = {0.f, 0.5f, 0.75f, 0.25f};
    auto ringCells = [&](bool front) {
        if (!ring) return;
        int n = static_cast<int>(std::ceil(r * ringOut / px));
        for (int gy = -n; gy <= n; gy++)
            for (int gx = -n; gx <= n; gx++) {
                float x = (gx + 0.5f) * px, y = (gy + 0.5f) * px;
                float u = std::sqrt(x * x + (y / ringFlat) * (y / ringFlat)) / r;
                if (u < ringIn || u > ringOut || (y >= 0.f) != front) continue;
                if (!front && x * x + y * y < r * r) continue;   // hidden behind the planet
                bool gap = u > 1.62f && u < 1.70f;               // the dark lane in the ring
                float k = gap ? 0.35f : (x > 0.f ? 1.f : 0.75f);
                sf::Color col = util::alpha(mix(sf::Color(0, 0, 0), ringCol, k), 255.f);
                gfx::rect(va, {c.x + gx * px, c.y + gy * px}, {px, px}, col);
            }
    };
    ringCells(false);
    int n = static_cast<int>(std::ceil(r / px));
    const sf::Vector3f L = {0.55f, -0.5f, 0.67f};
    for (int gy = -n; gy < n; gy++)
        for (int gx = -n; gx < n; gx++) {
            float x = (gx + 0.5f) * px / r, y = (gy + 0.5f) * px / r;
            float d2 = x * x + y * y;
            if (d2 > 1.f) continue;
            float z = std::sqrt(1.f - d2);
            float lit = std::clamp(x * L.x + y * L.y + z * L.z, 0.f, 1.f);
            lit += std::sin(y * bands + std::sin(x * 2.f + spin) * 0.6f) * 0.13f;
            lit += bayer[(gx & 1) + 2 * (gy & 1)] * 0.12f - 0.06f;
            sf::Color col = lit < 0.18f ? mix(sf::Color(4, 4, 12), dark, 0.55f) : lit < 0.45f ? dark : lit < 0.75f ? mid : light;
            if (d2 > 0.86f && x - y > 0.6f) col = mix(col, light, 0.6f);   // lit rim on the sun side
            gfx::rect(va, {c.x + gx * px, c.y + gy * px}, {px, px}, col);
        }
    ringCells(true);
}

static sf::Color diffColor(int d) {
    switch (d) {
        case 0: return {90, 215, 110};
        case 1: return {235, 195, 60};
        case 2: return {250, 125, 40};
        default: return {255, 60, 50};
    }
}

void Game::drawTitle() {
    gfx::rect(m_top, {0, 0}, {W, H}, sf::Color(4, 2, 16, 120));   // tint the drifting belt so the UI reads
    // twinkling four-point stars, fixed positions so they don't crawl
    for (int i = 0; i < 34; i++) {
        float sx = std::fmod(i * 397.f + 61.f, W), sy = 50.f + std::fmod(i * 211.f + 37.f, H - 110.f);
        float tw = std::sin(m_time * (1.3f + (i % 5) * 0.4f) + i * 1.7f);
        sf::Color sc = i % 3 == 0 ? sf::Color(150, 200, 255) : i % 3 == 1 ? sf::Color(230, 200, 255) : sf::Color(255, 240, 200);
        gfx::rect(m_top, {sx, sy}, {3.f, 3.f}, util::alpha(sc, 150.f + 90.f * tw));
        if (tw > 0.55f) {   // the sparkle arms
            sf::Color arm = util::alpha(sc, 120.f * (tw - 0.55f) / 0.45f);
            gfx::rect(m_top, {sx - 4.f, sy + 1.f}, {11.f, 1.f}, arm);
            gfx::rect(m_top, {sx + 1.f, sy - 4.f}, {1.f, 11.f}, arm);
        }
    }
    // the scenery: a big banded gas giant rising from the bottom left, a ringed planet top right
    pixelPlanet(m_top, {140.f, 640.f}, 200.f, 8.f, {44, 26, 80}, {78, 42, 112}, {128, 74, 136}, 9.f, m_time * 0.15f, sf::Color::Transparent);
    pixelPlanet(m_top, {1120.f, 190.f}, 52.f, 6.f, {110, 54, 30}, {170, 92, 40}, {225, 150, 70}, 14.f, 0.f, {120, 110, 150});
    pixelPlanet(m_top, {1000.f, 110.f}, 12.f, 4.f, {60, 80, 110}, {100, 130, 160}, {170, 200, 220}, 3.f, 0.f, sf::Color::Transparent);   // a small moon

    // header strip: pilot level on the left, hi-score in the middle, shards on the right
    gfx::rect(m_top, {0.f, 0.f}, {W, 46.f}, sf::Color(6, 4, 20, 235));
    gfx::rect(m_top, {0.f, 46.f}, {W, 2.f}, sf::Color(70, 50, 140));
    {
        const float px = 3.f, gx = W - 214.f, gy = 24.f;   // pixel shard gem
        gfx::rect(m_top, {gx - px, gy - 3 * px}, {2 * px, px}, sf::Color(170, 240, 255));
        gfx::rect(m_top, {gx - 2 * px, gy - 2 * px}, {4 * px, px}, sf::Color(120, 220, 250));
        gfx::rect(m_top, {gx - 3 * px, gy - px}, {6 * px, 2 * px}, sf::Color(80, 190, 235));
        gfx::rect(m_top, {gx - 2 * px, gy + px}, {4 * px, px}, sf::Color(50, 140, 200));
        gfx::rect(m_top, {gx - px, gy + 2 * px}, {2 * px, px}, sf::Color(40, 100, 170));
    }
    m_scene.draw(m_top);
    m_top.clear();

    drawLevelBar({24.f, 32.f}, 330.f);
    long hi = m_scores.empty() ? 0 : m_scores.front().score;
    std::string hs = std::to_string(std::min(hi, 99999999L));
    hs = std::string(hs.size() < 8 ? 8 - hs.size() : 0, '0') + hs;
    text("HI-SCORE", {W / 2, 14.f}, 8, sf::Color(235, 80, 70), 0.5f, 2.f);
    text(hs, {W / 2, 32.f}, 14, sf::Color(235, 235, 245), 0.5f, 2.f);
    text("SHARDS", {W - 196.f, 14.f}, 8, sf::Color(120, 210, 240), 0.f, 2.f);
    text(std::to_string(m_save.shards), {W - 196.f, 32.f}, 14, sf::Color(235, 235, 245), 0.f, 2.f);

    // the logo: chunky letters with a deep extruded shadow and a two-tone bevelled face
    {
        const float ly = 112.f;
        for (int i = 9; i >= 1; i--) {
            float k = i / 9.f;
            text(GAME_TITLE, {W / 2 + i * 0.8f, ly + i * 1.f}, 62, mix(sf::Color(70, 34, 110), sf::Color(24, 10, 46), k), 0.5f, i == 9 ? 3.f : 0.f);
        }
        text(GAME_TITLE, {W / 2, ly}, 62, sf::Color(220, 90, 30), 0.5f, 3.f);
        text(GAME_TITLE, {W / 2, ly - 4.f}, 62, sf::Color(250, 190, 45), 0.5f, 0.f);
        // a shine sweeps across the face every few seconds
        float sweep = std::fmod(m_time, 5.f) / 1.2f;
        if (sweep < 1.f) {
            float sx = W / 2 - 340.f + sweep * 680.f;
            sf::View v = m_scene.getView(), clip = v;
            clip.setScissor({{std::max(0.f, sx - 18.f) / W, 0.f}, {36.f / W, 1.f}});
            m_scene.setView(clip);
            text(GAME_TITLE, {W / 2, ly - 4.f}, 62, sf::Color(255, 240, 170), 0.5f, 0.f);
            m_scene.setView(v);
        }
        text("- BLAST EVERYTHING -", {W / 2, ly + 62.f}, 14, sf::Color(110, 215, 250), 0.5f, 2.f);
    }

    // the menu box: START up top, the three run settings as pickers, then the other screens
    const float bx = W / 2 - 230.f, bw = 460.f, by = 212.f, bh = 318.f;
    const float rowY[9] = {242.f, 290.f, 318.f, 346.f, 388.f, 414.f, 440.f, 466.f, 504.f};
    gfx::VA ui{sf::PrimitiveType::Triangles};
    gfx::pixelFrame(ui, {bx, by}, {bw, bh}, sf::Color(96, 72, 190), sf::Color(10, 8, 28, 235));
    gfx::rect(ui, {bx + 20.f, 266.f}, {bw - 40.f, 2.f}, sf::Color(50, 40, 100));
    gfx::rect(ui, {bx + 20.f, 366.f}, {bw - 40.f, 2.f}, sf::Color(50, 40, 100));
    gfx::rect(ui, {bx + 20.f, 484.f}, {bw - 40.f, 2.f}, sf::Color(50, 40, 100));
    float bob = std::floor(std::sin(m_time * 6.f) * 2.f + 2.f) * 2.f;   // arrow nudge, in whole pixels
    {
        float y = rowY[m_titleSel], h = m_titleSel == 0 ? 34.f : 24.f;
        gfx::rect(ui, {bx + 12.f, y - h / 2}, {bw - 24.f, h}, sf::Color(60, 36, 120, 200));
        gfx::rect(ui, {bx + 12.f, y - h / 2}, {3.f, h}, sf::Color(250, 190, 45));
        gfx::rect(ui, {bx + bw - 15.f, y - h / 2}, {3.f, h}, sf::Color(250, 190, 45));
        bool picker = m_titleSel >= 1 && m_titleSel <= 3;
        if (!picker) {
            gfx::pixelArrow(ui, {bx + 40.f + bob, y}, 3.f, 1, sf::Color(250, 190, 45));
            gfx::pixelArrow(ui, {bx + bw - 40.f - bob, y}, 3.f, -1, sf::Color(250, 190, 45));
        }
    }
    for (int i = 0; i < 9; i++) {
        float h = i == 0 ? 34.f : 24.f;
        hit(sf::FloatRect({bx + 12.f, rowY[i] - h / 2}, {bw - 24.f, h}), i);
    }
    // picker arrows sit either side of the value
    const float valX = bx + bw - 120.f;
    for (int i = 1; i <= 3; i++)
        if (i == m_titleSel) {
            gfx::pixelArrow(ui, {valX - 92.f - bob / 2, rowY[i]}, 2.f, -1, sf::Color(250, 190, 45));
            gfx::pixelArrow(ui, {valX + 92.f + bob / 2, rowY[i]}, 2.f, 1, sf::Color(250, 190, 45));
        }
    m_scene.draw(ui);

    bool blink = std::fmod(m_time, 1.f) < 0.6f;
    text("START GAME", {W / 2, rowY[0]}, m_titleSel == 0 ? 22 : 18,
         m_titleSel == 0 ? (blink ? sf::Color(255, 210, 70) : sf::Color(255, 150, 40)) : sf::Color(200, 170, 90), 0.5f, 3.f);
    const char* labels[3] = {"MODE", "PLAYERS", "DIFFICULTY"};
    std::string vals[3] = {m_versus && m_nPlayers == 2 ? "VERSUS" : MODES[static_cast<int>(m_mode)].name, m_nPlayers == 2 ? (m_versus ? "2 VERSUS" : "2 CO-OP") : "1", diff().name};
    sf::Color valCol[3] = {sf::Color(110, 215, 250), sf::Color(120, 230, 130), diffColor(m_set.difficulty)};
    for (int i = 0; i < 3; i++) {
        bool s = m_titleSel == i + 1;
        text(labels[i], {bx + 34.f, rowY[i + 1]}, 10, s ? sf::Color(235, 235, 245) : sf::Color(140, 135, 175), 0.f, 2.f);
        text(vals[i], {valX, rowY[i + 1]}, s ? 12 : 10, s ? valCol[i] : mix(valCol[i], sf::Color(120, 120, 140), 0.35f), 0.5f, 2.f);
    }
    const char* rest[4] = {"HANGAR", "SCOREBOARD", "ACHIEVEMENTS", "SETTINGS"};
    for (int i = 0; i < 4; i++) {
        bool s = m_titleSel == i + 4;
        text(rest[i], {W / 2, rowY[i + 4]}, s ? 14 : 12, s ? sf::Color(255, 255, 255) : sf::Color(170, 165, 200), 0.5f, 2.f);
    }
    text("QUIT GAME", {W / 2, rowY[8]}, m_titleSel == 8 ? 12 : 10, m_titleSel == 8 ? sf::Color(255, 110, 100) : sf::Color(170, 90, 100), 0.5f, 2.f);

    {   // under the box: what the highlighted row is about, then a tip (or the difficulty's rules)
        if (m_titleSel != m_tipSel || m_time - m_tipT > 7.f) {   // new tip when the cursor moves, or every 7 s
            int n = static_cast<int>(std::size(TITLE_TIPS));
            m_tip = (m_tip + 1 + irand(0, n - 2)) % n;
            m_tipSel = m_titleSel;
            m_tipT = m_time;
        }
        bool vet = m_set.difficulty == 3;
        std::string head;
        sf::Color headCol(110, 215, 250);
        unsigned headSize = 10;
        switch (m_titleSel) {
            case 1:
                head = MODES[static_cast<int>(m_mode)].desc;
                if (m_mode == Mode::Daily) {
                    unsigned keep = m_muts;
                    m_muts = dailyMutators();
                    head = "TODAY: " + mutatorNames();
                    m_muts = keep;
                }
                break;
            case 2: head = m_nPlayers == 1 ? "JUST YOU AGAINST THE BELT" : m_versus ? "VERSUS: SHOOT ROCKS FOR POINTS, SHOOT YOUR FRIEND FOR FUN. LAST PILOT FLYING WINS" : "COUCH CO-OP: TWO SHIPS, ONE SHARED POOL OF LIVES"; break;
            case 0: case 3:   // the difficulty sizes you up (Veteran's in red)
                head = diff().taunt;
                headCol = vet ? sf::Color(255, 60, 50) : sf::Color(235, 235, 245);
                headSize = vet ? 12 : 10;
                break;
            case 4: head = "SPEND SHARDS ON UPGRADES AND SHIP PAINT JOBS"; break;
            case 5: head = "THE TOP 10 FOR EACH MODE"; break;
            case 6: {
                int got = std::popcount(m_save.ach), total = static_cast<int>(std::size(ACHIEVEMENTS));
                head = std::to_string(got) + " OF " + std::to_string(total) + " UNLOCKED. SOME OF THEM UNLOCK SKINS";
                break;
            }
            case 7: head = "VIDEO, SOUND, CONTROLS, GAMEPLAY OPTIONS AND THE GUIDE"; break;
            default: head = "BACK TO THE DESKTOP. THE ROCKS WILL WAIT."; break;
        }
        text(head, {W / 2, 558.f}, headSize, headCol, 0.5f, 2.f);
        if (m_titleSel == 3) text(diff().desc, {W / 2, 586.f}, 8, sf::Color(170, 170, 190), 0.5f, 2.f);
        else {
            float a = std::min(1.f, (m_time - m_tipT) * 4.f);
            text(TITLE_TIPS[m_tip], {W / 2, 586.f}, 8, sf::Color(170, 165, 200, u8(255.f * a)), 0.5f, 2.f);
        }
    }

    // your ship idles beside the box in its current paint job, thrusters ticking over
    {
        gfx::VA ship{sf::PrimitiveType::Triangles};
        sf::Vector2f sp{1010.f, 470.f + std::sin(m_time * 1.6f) * 8.f};
        float fl = 10.f + std::fmod(m_time * 37.f, 1.f) * 8.f;
        sf::Color fc = skinFlame(m_time, m_save.skin);
        for (int k = 0; k < 4; k++)   // stepped pixel flame
            gfx::rect(ship, {sp.x - 6.f + k * 1.5f, sp.y + 30.f + k * fl * 0.3f}, {12.f - k * 3.f, fl * 0.3f}, util::alpha(fc, 220.f - k * 45.f));
        drawShipShape(ship, ship, sp, -90.f, 30.f, sf::Color::White, 255.f, m_save.skin);
        m_scene.draw(ship);
        text(SKINS[m_save.skin].name, {sp.x, 526.f}, 8, sf::Color(150, 145, 185), 0.5f, 2.f);
        if (m_idleT > 9.f)   // leave the menu alone and the pilot nods off
            for (int z = 0; z < 3; z++) {
                float t = std::fmod(m_time * 0.7f + z * 0.33f, 1.f);
                text("Z", sp + sf::Vector2f{26.f + t * 30.f, -30.f - t * 50.f}, static_cast<unsigned>(8 + z * 3), sf::Color(200, 200, 255, u8(220.f * (1.f - t))), 0.5f, 2.f);
            }
    }

    {   // the legends and logbook take turns on one ticker line
        float t = m_time / 6.f;
        int i = static_cast<int>(t);
        float f = t - std::floor(t);
        float a = std::min({1.f, f * 6.f, (1.f - f) * 6.f});
        bool legend = i % 2 == 0;
        const LoreCard& c = legend ? LEGENDS[(i / 2) % std::size(LEGENDS)] : LORE[(i / 2) % std::size(LORE)];
        std::string body = c.body;
        std::replace(body.begin(), body.end(), '\n', ' ');
        gfx::VA bar{sf::PrimitiveType::Triangles};
        gfx::rect(bar, {0.f, 636.f}, {W, 40.f}, sf::Color(6, 4, 20, 210));
        gfx::rect(bar, {0.f, 636.f}, {W, 2.f}, sf::Color(70, 50, 140));
        gfx::rect(bar, {0.f, 674.f}, {W, 2.f}, sf::Color(70, 50, 140));
        m_scene.draw(bar);
        text(legend ? "LEGENDS OF THE BELT" : "FROM THE LOGBOOK", {W / 2, 648.f}, 8, sf::Color(250, 190, 45, u8(255.f * a)), 0.5f, 2.f);
        text(std::string(c.title) + ":  " + body, {W / 2, 664.f}, 8, util::alpha(c.col, 255.f * a), 0.5f, 2.f);
    }
    text("KEYBOARD, MOUSE OR GAMEPAD   CONTROLS + GUIDE ARE IN SETTINGS   M MUTE", {W / 2, H - 22.f}, 8, sf::Color(130, 130, 155), 0.5f);
}

// ======================================================================= game over

void Game::drawGameOver() {
    float fade = std::min(1.f, m_stateT * 1.5f);
    gfx::rect(m_top, {0, 0}, {W, H}, sf::Color(0, 0, 0, u8(170 * fade)));
    if (m_entering) {
        for (int i = 0; i < 3; i++) {
            sf::Vector2f p{W / 2 - 75.f + i * 50.f, 470.f};
            gfx::rect(m_top, p - sf::Vector2f{20, 24}, {40, 48}, sf::Color(30, 30, 50));
            bool cur = static_cast<int>(m_initials.size()) == i && std::fmod(m_time, 0.6f) < 0.35f;
            gfx::rect(m_top, p + sf::Vector2f{-20, 22}, {40, 3}, cur ? sf::Color(255, 140, 0) : sf::Color(90, 90, 120));
        }
    }
    m_scene.draw(m_top);
    m_top.clear();
    if (m_stateT < 0.3f) return;

    float pop = std::max(0.f, 0.6f - m_stateT) * 60.f;
    if (m_vsWinner >= 0) {   // versus result
        text(m_vsWinner == 0 ? "PLAYER 1 WINS!" : "PLAYER 2 WINS!", {W / 2 + frand(-pop, pop), 150.f}, 48, m_vsWinner == 0 ? sf::Color(255, 200, 60) : sf::Color(110, 215, 250), 0.5f, 4.f);
        char vb[160];
        std::snprintf(vb, sizeof vb, "P1  %ld PTS  %d KILLS        P2  %ld PTS  %d KILLS", m_vsScore[0], m_vsKills[0], m_vsScore[1], m_vsKills[1]);
        text(vb, {W / 2, 230.f}, 12, sf::Color::White, 0.5f, 2.f);
        text(m_vsScore[m_vsWinner] >= m_vsScore[1 - m_vsWinner] ? "AND MORE POINTS TOO. TOTAL DOMINATION." : "FEWER POINTS, BUT STILL BREATHING. THAT'S WHAT COUNTS.", {W / 2, 262.f}, 10, sf::Color(200, 200, 220), 0.5f, 2.f);
        if (m_stateT > 0.8f) {
            button("Y  REMATCH", {W / 2 - 160.f, 350.f}, 16, m_goSel == 0, 600);
            button("N  TITLE", {W / 2 + 160.f, 350.f}, 16, m_goSel == 1, 601);
            if (!m_replay.empty()) button("R  WATCH REPLAY", {W / 2, 396.f}, 12, m_goSel == 2, 602);
        }
        return;
    }
    text("Game Over!", {W / 2 + frand(-pop, pop), 150.f}, 56, sf::Color::Red, 0.5f, 4.f);   // the original line, kept
    char buf[128];
    std::snprintf(buf, sizeof buf, "SCORE %ld", m_score);
    text(buf, {W / 2, 230.f}, 20, sf::Color::White, 0.5f, 3.f);
    std::snprintf(buf, sizeof buf, "WAVE %d    BEST COMBO %d    ROCKS SMASHED %d", m_wave, m_bestCombo, m_kills);
    text(buf, {W / 2, 270.f}, 10, sf::Color(200, 200, 220), 0.5f, 2.f);
    if (!m_demo) {
        std::snprintf(buf, sizeof buf, "SHARDS EARNED +%ld   (BANK: %ld)", m_runShards, m_save.shards);
        text(buf, {W / 2, 296.f}, 10, sf::Color(150, 235, 255), 0.5f, 2.f);
        if (pilotLevel() > m_levelBefore)
            text("LEVEL UP! PILOT LEVEL " + std::to_string(pilotLevel()), {W / 2, 318.f}, 10, hsv(m_time * 300.f, 0.5f, 1.f), 0.5f, 2.f);
        else
            text("+" + std::to_string(m_score) + " XP", {W / 2, 318.f}, 10, sf::Color(210, 170, 255), 0.5f, 2.f);
    }

    if (m_entering) {
        // only a real #1 is a NEW HIGH SCORE; anything else that makes the table is a top-10 entry
        if (m_newBest) text("NEW HIGH SCORE!", {W / 2, 340.f}, 28, hsv(m_time * 300.f, 0.7f, 1.f), 0.5f, 3.f);
        else text("TOP 10! YOU PLACED #" + std::to_string(m_newRank + 1), {W / 2, 340.f}, 22, sf::Color(255, 200, 60), 0.5f, 3.f);
        text("TYPE YOUR INITIALS", {W / 2, 400.f}, 12, sf::Color(255, 200, 60), 0.5f, 2.f);
        for (size_t i = 0; i < m_initials.size(); i++)
            text(std::string(1, m_initials[i]), {W / 2 - 75.f + i * 50.f, 470.f}, 28, sf::Color::White, 0.5f);
        if (m_initials.size() < 3)   // gamepad / arrow-key letter picker
            text(std::string(1, m_curLetter), {W / 2 - 75.f + m_initials.size() * 50.f, 470.f}, 28, sf::Color(255, 140, 0, u8(140 + 100 * std::sin(m_time * 6.f))), 0.5f);
        text(m_initials.size() < 3 ? "UP/DOWN PICK A LETTER   ENTER ADD" : "ENTER TO CONFIRM", {W / 2, 540.f}, 10, sf::Color(150, 150, 170), 0.5f);
        return;
    }
    if (m_stateT > 0.8f) {   // same pulsing orange prompt as the original, now clickable
        button("Y  RESTART", {W / 2 - 160.f, 350.f}, 16, m_goSel == 0, 600);
        button("N  TITLE", {W / 2 + 160.f, 350.f}, 16, m_goSel == 1, 601);
        if (!m_replay.empty()) button("R  WATCH REPLAY", {W / 2, 396.f}, 12, m_goSel == 2, 602);
    }
    if (m_mode != Mode::Arcade) text(MODES[static_cast<int>(m_mode)].name, {W / 2, 198.f}, 10, sf::Color(255, 200, 60), 0.5f, 2.f);
    for (size_t i = 0; i < std::min<size_t>(m_scores.size(), 5); i++) {
        const auto& h = m_scores[i];
        std::snprintf(buf, sizeof buf, "%zu. %-3s %9ld  W%d", i + 1, h.name.c_str(), h.score, h.wave);
        bool mine = static_cast<int>(i) == m_newRank;
        text(buf, {W / 2, 440.f + i * 24.f}, 12, mine ? hsv(m_time * 300.f, 0.7f, 1.f) : sf::Color(200, 200, 220), 0.5f, 2.f);
    }
}

// ======================================================================= hangar

void Game::drawHangar() {
    gfx::rect(m_top, {0, 0}, {W, H}, sf::Color(0, 0, 0, 150));
    // panels
    gfx::rect(m_top, {60.f, 120.f}, {640.f, 520.f}, sf::Color(10, 10, 25, 220));
    gfx::rect(m_top, {740.f, 120.f}, {480.f, 520.f}, sf::Color(10, 10, 25, 220));
    gfx::rect(m_top, {60.f, 120.f}, {640.f, 3.f}, hsv(m_time * 100.f, 0.7f, 1.f));
    gfx::rect(m_top, {740.f, 120.f}, {480.f, 3.f}, hsv(m_time * 100.f + 120.f, 0.7f, 1.f));
    // tabs
    for (int t = 0; t < 2; t++) {
        sf::Color c = t == m_hangarTab ? sf::Color(255, 140, 0) : sf::Color(40, 40, 60);
        gfx::rect(m_top, {60.f + t * 200.f, 84.f}, {190.f, 30.f}, c);
    }
    int count = m_hangarTab == 0 ? static_cast<int>(Upg::COUNT) : SKIN_COUNT;
    const int VISIBLE = 9;
    // The list only scrolls when the selection leaves the visible window, so rows never slide under the mouse.
    if (m_hangarSel < m_hangarScroll) m_hangarScroll = m_hangarSel;
    if (m_hangarSel >= m_hangarScroll + VISIBLE) m_hangarScroll = m_hangarSel - VISIBLE + 1;
    m_hangarScroll = std::clamp(m_hangarScroll, 0, std::max(0, count - VISIBLE));
    int scroll = m_hangarScroll;
    int shown = std::min(count, VISIBLE);
    const float rowH = 50.f, top = 140.f;
    gfx::rect(m_top, {64.f, top + (m_hangarSel - scroll) * rowH}, {632.f, rowH - 4.f}, sf::Color(255, 140, 0, 50));
    gfx::rect(m_top, {64.f, top + (m_hangarSel - scroll) * rowH}, {4.f, rowH - 4.f}, sf::Color(255, 140, 0));
    if (count > VISIBLE) {   // scrollbar
        float h = 450.f * VISIBLE / count, y = top + 450.f * scroll / count;
        gfx::rect(m_top, {690.f, top}, {4.f, 450.f}, sf::Color(40, 40, 60));
        gfx::rect(m_top, {690.f, y}, {4.f, h}, sf::Color(255, 140, 0));
    }
    if (m_hangarTab == 0)
        for (int row = 0; row < shown; row++) {
            int i = row + scroll;
            const auto& u = UPGRADES[i];
            for (int l = 0; l < u.maxLevel; l++) {
                sf::Vector2f p{460.f + l * 26.f, top + row * rowH + 16.f};
                gfx::rect(m_top, p, {20.f, 14.f}, sf::Color(60, 60, 80));
                if (l < m_save.up[i]) gfx::rect(m_top, p + sf::Vector2f{2, 2}, {16.f, 10.f}, sf::Color(120, 230, 255));
            }
        }
    // big ship preview
    int previewSkin = m_hangarTab == 1 ? m_hangarSel : m_save.skin;
    sf::Vector2f pc{980.f, 300.f};
    float ang = -90.f + std::sin(m_time * 0.8f) * 25.f;
    gfx::VA glow{sf::PrimitiveType::Triangles};
    for (int sgn = -1; sgn <= 1; sgn += 2) {
        if (SKINS[previewSkin].style != SkinStyle::Fighter) break;
        sf::Vector2f side = dir(ang + 90.f) * (60.f * 0.26f * sgn);
        sf::Vector2f back = pc - dir(ang) * 60.f * 0.9f + side, perp = dir(ang + 90.f) * 60.f * 0.12f;
        sf::Vector2f tip = back - dir(ang) * (66.f + frand(0, 40.f));
        sf::Color fc = SKINS[previewSkin].rainbow ? hsv(m_time * 400.f, 0.8f, 1.f) : SKINS[previewSkin].flame;
        gfx::tri(glow, back + perp, back - perp, tip, util::alpha(fc, 230), util::alpha(fc, 230), sf::Color(255, 120, 40, 0));
    }
    drawShipShape(m_top, glow, pc, ang, 60.f, sf::Color::White, 255.f, previewSkin);
    m_scene.draw(m_top);
    m_top.clear();
    sf::RenderStates add;
    add.blendMode = sf::BlendAdd;
    m_scene.draw(glow, add);

    // ---- text
    text("HANGAR", {60.f, 50.f}, 28, sf::Color::White, 0.f, 3.f);
    {
        gfx::VA icon{sf::PrimitiveType::Triangles};
        gfx::poly(icon, {W - 250.f, 50.f}, {{1.f, 0.f}, {0.f, 0.6f}, {-1.f, 0.f}, {0.f, -0.6f}}, 90.f, 12.f, sf::Color(120, 230, 255), sf::Color::White);
        m_scene.draw(icon);
        text(std::to_string(m_save.shards) + " SHARDS", {W - 232.f, 50.f}, 16, sf::Color(150, 235, 255), 0.f, 2.f);
    }
    text("UPGRADES", {155.f, 99.f}, 12, m_hangarTab == 0 ? sf::Color::Black : sf::Color(180, 180, 200), 0.5f);
    text("SHIP SKINS", {355.f, 99.f}, 12, m_hangarTab == 1 ? sf::Color::Black : sf::Color(180, 180, 200), 0.5f);
    hit(sf::FloatRect({60.f, 84.f}, {190.f, 30.f}), 200);
    hit(sf::FloatRect({260.f, 84.f}, {190.f, 30.f}), 201);
    button("BACK", {W - 110.f, 99.f}, 10, false, 299);

    for (int row = 0; row < shown; row++) {
        int i = row + scroll;
        float y = top + row * rowH + 23.f;
        hit(sf::FloatRect({64.f, top + row * rowH}, {632.f, rowH - 4.f}), 100 + i);
        bool sel = i == m_hangarSel;
        if (m_hangarTab == 0) {
            const auto& u = UPGRADES[i];
            int lvl = m_save.up[i];
            text(u.name, {84.f, y - 8.f}, 12, sel ? sf::Color::White : sf::Color(200, 200, 215), 0.f);
            text(u.desc, {84.f, y + 10.f}, 8, sf::Color(140, 140, 165), 0.f);
            std::string price = lvl >= u.maxLevel ? "MAXED" : std::to_string(u.cost[lvl]);
            bool afford = lvl < u.maxLevel && m_save.shards >= u.cost[lvl];
            text(price, {676.f, y}, 12, lvl >= u.maxLevel ? sf::Color(120, 255, 120) : afford ? sf::Color(150, 235, 255) : sf::Color(255, 90, 90), 1.f);
        } else {
            const auto& sk = SKINS[i];
            bool locked = !m_save.owned[i] && sk.cost < 0;
            sf::Color nc = locked ? sf::Color(110, 110, 130) : sk.rainbow ? hsv(m_time * 200.f + i * 30.f, 0.6f, 1.f) : mix(sk.hull, sf::Color::White, 0.3f);
            text(sk.name, {84.f, y - 8.f}, 12, nc, 0.f);
            std::string desc = sk.desc;
            if (locked)
                for (const auto& a : ACHIEVEMENTS) if (a.skin == i) desc = "ACHIEVEMENT: " + std::string(a.name);
            text(desc, {84.f, y + 10.f}, 8, locked ? sf::Color(200, 160, 90) : sf::Color(140, 140, 165), 0.f);
            bool p1 = i == m_save.skin, p2 = i == m_save.skin2 && m_nPlayers == 2;
            std::string status = p1 && p2 ? "P1+P2" : p1 ? (m_nPlayers == 2 ? "P1" : "EQUIPPED") : p2 ? "P2" : m_save.owned[i] ? "OWNED" : locked ? "LOCKED" : std::to_string(sk.cost);
            sf::Color sc = p1 || p2 ? sf::Color(120, 255, 120) : m_save.owned[i] ? sf::Color(200, 200, 215) : locked ? sf::Color(200, 160, 90)
                         : m_save.shards >= sk.cost ? sf::Color(150, 235, 255) : sf::Color(255, 90, 90);
            text(status, {676.f, y}, 12, sc, 1.f);
        }
    }

    // right panel caption
    if (m_hangarTab == 1) {
        text(SKINS[m_hangarSel].name, {980.f, 450.f}, 16, sf::Color::White, 0.5f, 2.f);
        bool owned = m_save.owned[m_hangarSel];
        std::string line = owned ? (m_hangarSel == m_save.skin ? "EQUIPPED" : "ENTER / CLICK AGAIN TO EQUIP") : SKINS[m_hangarSel].cost < 0 ? "EARN IT WITH AN ACHIEVEMENT" : "ENTER / CLICK AGAIN TO BUY";
        text(line, {980.f, 485.f}, 10, sf::Color(255, 200, 60), 0.5f);
        if (owned) text("2 / RIGHT-CLICK / PAD Y: EQUIP FOR PLAYER 2", {980.f, 515.f}, 8, sf::Color(255, 170, 80), 0.5f);
    } else {
        const auto& u = UPGRADES[m_hangarSel];
        int lvl = m_save.up[m_hangarSel];
        text(u.name, {980.f, 450.f}, 16, sf::Color::White, 0.5f, 2.f);
        text("LEVEL " + std::to_string(lvl) + " / " + std::to_string(u.maxLevel), {980.f, 485.f}, 10, sf::Color(150, 235, 255), 0.5f);
        text(lvl >= u.maxLevel ? "FULLY UPGRADED" : "ENTER TO BUY FOR " + std::to_string(u.cost[lvl]), {980.f, 515.f}, 10, sf::Color(255, 200, 60), 0.5f);
    }
    {   // a tip about whatever is selected, wrapped to fit the panel
        std::string tip = m_hangarTab == 0 ? HANGAR_TIPS[m_hangarSel] : SKIN_TIPS[static_cast<int>(m_time / 6.f) % std::size(SKIN_TIPS)];
        std::string out, line, word;
        auto flush = [&] { if (!out.empty()) out += '\n'; out += line; line.clear(); };
        for (size_t i = 0; i <= tip.size(); i++) {
            if (i == tip.size() || tip[i] == ' ') {
                if (!line.empty() && line.size() + 1 + word.size() > 30) flush();
                if (!word.empty()) line += (line.empty() ? "" : " ") + word;
                word.clear();
            } else word += tip[i];
        }
        if (!line.empty()) flush();
        text("TIP", {980.f, 562.f}, 8, sf::Color(250, 190, 45), 0.5f, 2.f);
        text(out, {980.f, 604.f}, 8, sf::Color(170, 165, 200), 0.5f, 2.f);
    }
    if (m_hangarMsgT > 0.f)
        text(m_hangarMsg, {W / 2, 670.f}, 16, util::alpha(hsv(m_time * 300.f, 0.5f, 1.f), std::min(1.f, m_hangarMsgT * 3.f) * 255.f), 0.5f, 3.f);
    else
        text("UP/DOWN SELECT   LEFT/RIGHT SWITCH TAB   ENTER OR CLICK BUY / EQUIP   ESC BACK", {W / 2, 670.f}, 8, sf::Color(150, 150, 170), 0.5f);
}

// The arcade CONTINUE? screen: a big countdown digit, the price, and what you give up.
void Game::drawContinue() {
    gfx::VA va{sf::PrimitiveType::Triangles};
    gfx::rect(va, {0, 0}, {W, H}, sf::Color(0, 0, 0, 150));
    const float bw = 520.f, bh = 330.f, bx = W / 2 - bw / 2, by = H / 2 - bh / 2;
    gfx::pixelFrame(va, {bx, by}, {bw, bh}, sf::Color(96, 72, 190), sf::Color(10, 8, 28, 240));
    m_scene.draw(va);
    bool blink = std::fmod(m_time, 0.8f) < 0.5f;
    text("CONTINUE?", {W / 2, by + 44.f}, 30, blink ? sf::Color(250, 190, 45) : sf::Color(220, 90, 30), 0.5f, 3.f);
    int digit = std::clamp(static_cast<int>(std::ceil(m_contT)) - 1, 0, 9);
    float pop = std::fmod(m_contT, 1.f);   // each new digit lands big, then settles
    unsigned size = static_cast<unsigned>(72.f + 24.f * std::max(0.f, pop - 0.75f) * 4.f);
    text(std::to_string(digit), {W / 2, by + 136.f}, size, digit <= 3 ? sf::Color(255, 70, 60) : sf::Color(235, 235, 245), 0.5f, 4.f);
    text("ENTER / Y:  PAY " + std::to_string(continueCost()) + " SHARDS", {W / 2, by + 214.f}, 12, sf::Color(120, 230, 130), 0.5f, 2.f);
    text("YOU KEEP THE WAVE AND YOUR UPGRADES. YOUR SCORE STARTS OVER\n(YOUR BEST STRETCH IS WHAT GOES ON THE SCOREBOARD)", {W / 2, by + 252.f}, 8, sf::Color(190, 185, 215), 0.5f, 2.f);
    text("ESC / N: GIVE UP      ANY OTHER KEY: COUNT FASTER", {W / 2, by + 296.f}, 8, sf::Color(140, 135, 175), 0.5f, 2.f);
    text("WALLET: " + std::to_string(wallet()) + "    CONTINUES LEFT: " + std::to_string(3 - m_contUsed), {W / 2, by + bh + 20.f}, 8, sf::Color(120, 210, 240), 0.5f, 2.f);
}

// Wave clear as an old-school bonus screen: each line ticks in and counts up, then the total.
void Game::drawTally(float dur) {
    float t = m_phaseT;
    float a = 255.f * std::min({1.f, t * 5.f, (dur - t) * 3.f});
    unsigned size = static_cast<unsigned>(44 + std::max(0.f, 1.f - t * 4.f) * 30);
    text("WAVE " + std::to_string(m_wave) + " CLEAR!", {W / 2, H / 2 - 96.f}, size, util::alpha(sf::Color(120, 255, 120), a), 0.5f, 4.f);
    auto fmt = [](long v) {
        std::string s = std::to_string(v), o;
        for (size_t i = 0; i < s.size(); i++) { if (i && (s.size() - i) % 3 == 0) o += ','; o += s[i]; }
        return o;
    };
    auto count = [&](float start, long v) {   // counts up over a quarter second once its line appears
        float k = std::clamp((t - start) / 0.25f, 0.f, 1.f);
        return static_cast<long>(static_cast<double>(v) * k);
    };
    int secs = static_cast<int>(m_waveTime);
    std::string time = std::to_string(secs / 60) + ":" + (secs % 60 < 10 ? "0" : "") + std::to_string(secs % 60);
    struct Line { float at; std::string left, right; sf::Color col; };
    std::vector<Line> lines = {
        {0.25f, "ROCKS SMASHED", std::to_string(count(0.25f, m_waveRocks)), sf::Color(200, 200, 220)},
        {0.50f, "WAVE BONUS", "+" + fmt(count(0.50f, m_tallyBase)), sf::Color(255, 220, 120)},
        {0.75f, "TIME " + time, m_tallySpeed > 0 ? "+" + fmt(count(0.75f, m_tallySpeed)) : "TOO SLOW", m_tallySpeed > 0 ? sf::Color(110, 215, 250) : sf::Color(150, 140, 160)},
        {1.00f, "NO DAMAGE", m_tallyFlawless ? "X3 FLAWLESS!" : "-", m_tallyFlawless ? sf::Color(255, 150, 60) : sf::Color(150, 140, 160)},
    };
    const float lx = W / 2 - 230.f, rx = W / 2 + 230.f;
    float y = H / 2 - 36.f;
    gfx::VA dots{sf::PrimitiveType::Triangles};
    for (const auto& l : lines) {
        if (t >= l.at) {
            text(l.left, {lx, y}, 12, util::alpha(l.col, a), 0.f, 2.f);
            text(l.right, {rx, y}, 12, util::alpha(l.col, a), 1.f, 2.f);
            for (float x = lx + 190.f; x < rx - 150.f; x += 12.f) gfx::rect(dots, {x, y + 2.f}, {4.f, 4.f}, util::alpha(sf::Color(90, 80, 130), a));
        }
        y += 28.f;
    }
    m_scene.draw(dots);
    if (t >= 1.3f) {
        bool blink = std::fmod(m_time, 0.5f) < 0.3f;
        text("TOTAL  +" + fmt(count(1.3f, m_tallyTotal)), {W / 2, y + 16.f}, 20, util::alpha(blink ? sf::Color(255, 210, 70) : sf::Color(255, 150, 40), a), 0.5f, 3.f);
    }
}

// VERSUS: each pilot's score and lives in their own corner (P1 left, P2 right), and the kill tally.
void Game::drawVersusHud() {
    const sf::Color c1(255, 200, 60), c2(110, 215, 250);
    text("P1", {24.f, 24.f}, 10, c1, 0.f, 2.f);
    text(std::to_string(m_vsScore[0]), {24.f, 50.f}, 22, sf::Color::White, 0.f, 3.f);
    text("P2", {W - 24.f, 160.f}, 10, c2, 1.f, 2.f);
    text(std::to_string(m_vsScore[1]), {W - 24.f, 186.f}, 22, sf::Color::White, 1.f, 3.f);
    gfx::VA va{sf::PrimitiveType::Triangles};
    for (int i = 0; i < m_vsLives[0]; i++) drawShipShape(va, va, {32.f + i * 26.f, 80.f}, -90.f, 8.f, sf::Color::White, 255.f, m_save.skin);
    for (int i = 0; i < m_vsLives[1]; i++) drawShipShape(va, va, {W - 32.f - i * 26.f, 214.f}, -90.f, 8.f, sf::Color::White, 255.f, m_save.skin2);
    m_scene.draw(va);
    for (int q = 0; q < 2; q++) {   // each pilot's own armor and shield, under their lives
        float x = q == 0 ? 24.f : W - 24.f, y = q == 0 ? 104.f : 238.f;
        std::string st;
        if (armorOf(q) > 0) st += "ARMOR " + std::to_string(armorOf(q));
        if (shieldOf(q) > 0.f) st += std::string(st.empty() ? "" : "  ") + "SHIELD " + std::to_string(static_cast<int>(std::ceil(shieldOf(q))));
        if (!st.empty()) text(st, {x, y}, 8, sf::Color(80, 255, 255), q == 0 ? 0.f : 1.f, 2.f);
    }
    text("KILLS  " + std::to_string(m_vsKills[0]) + " - " + std::to_string(m_vsKills[1]), {W / 2, 80.f}, 10, sf::Color(255, 120, 90), 0.5f, 2.f);
}

// Every wave gets its own backdrop, built from the wave's seed: one or two pixel-art planets
// (some ringed), a few moons, maybe a distant galaxy or a comet crawling across. It's all drawn
// dim and behind everything, so it never reads as something you can crash into.
void Game::drawScenery() {
    std::mt19937 rng(m_bgSeed);
    auto R = [&](int a, int b) { return std::uniform_int_distribution<int>(a, b)(rng); };
    auto F = [&](float a, float b) { return std::uniform_real_distribution<float>(a, b)(rng); };
    float fade = std::clamp((m_time - m_bgT0) / 2.5f, 0.f, 1.f);
    auto dimC = [&](sf::Color c, float k = 0.5f) { return mix(sf::Color(5, 6, 14), c, k * fade); };
    static const sf::Color PAL[8][3] = {
        {{52, 30, 92}, {92, 48, 128}, {150, 86, 150}},     // violet gas giant
        {{110, 54, 30}, {170, 92, 40}, {225, 150, 70}},    // rust
        {{20, 70, 80}, {40, 120, 120}, {110, 190, 170}},   // teal ocean
        {{90, 24, 30}, {150, 50, 50}, {220, 110, 90}},     // red desert
        {{50, 70, 110}, {90, 130, 170}, {180, 210, 230}},  // ice
        {{30, 70, 40}, {60, 120, 60}, {140, 190, 110}},    // jungle
        {{90, 80, 50}, {150, 130, 80}, {215, 195, 140}},   // sand
        {{100, 40, 80}, {160, 70, 120}, {230, 140, 180}},  // candy
    };
    gfx::VA va{sf::PrimitiveType::Triangles};
    // a distant spiral galaxy
    if (R(0, 9) < 4) {
        sf::Vector2f g{F(150.f, W - 150.f), F(100.f, H - 100.f)};
        float tilt = F(0.35f, 0.7f), rot = F(0.f, 6.28f), hue = F(0.f, 360.f);
        for (int i = 0; i < 140; i++) {
            float t = i / 140.f, arm = (i % 2) * PI;
            float a = rot + arm + t * 7.f, rr = 6.f + t * 70.f;
            sf::Vector2f p{std::cos(a) * rr, std::sin(a) * rr * tilt};
            gfx::rect(va, g + p, {2.f, 2.f}, hsv(hue + t * 40.f, 0.4f, 1.f, 70.f * fade * (1.f - t * 0.6f)));
        }
        gfx::glow(va, g, 26.f, hsv(hue, 0.3f, 1.f, 40.f * fade));
    }
    // planets: usually one big one hanging off an edge, sometimes a second smaller one
    int planets = R(1, 2);
    for (int i = 0; i < planets; i++) {
        float r = i == 0 ? F(90.f, 190.f) : F(35.f, 70.f);
        sf::Vector2f c;
        if (i == 0) {   // the big one sits partly off screen so it frames the play area
            int edge = R(0, 3);
            c = edge == 0 ? sf::Vector2f{F(-r * 0.4f, r * 0.3f), F(r, H - r)} : edge == 1 ? sf::Vector2f{W + F(-r * 0.3f, r * 0.4f), F(r, H - r)}
              : edge == 2 ? sf::Vector2f{F(r, W - r), H + F(-r * 0.3f, r * 0.4f)} : sf::Vector2f{F(r, W - r), F(-r * 0.4f, r * 0.3f)};
        } else c = {F(120.f, W - 120.f), F(90.f, H - 90.f)};
        const auto& pal = PAL[R(0, 7)];
        bool ringed = R(0, 9) < 4;
        sf::Color ring = ringed ? dimC(PAL[R(0, 7)][2], 0.45f) : sf::Color::Transparent;
        float px = r > 120.f ? 8.f : r > 60.f ? 6.f : 4.f;
        pixelPlanet(va, c, r, px, dimC(pal[0]), dimC(pal[1]), dimC(pal[2]), F(3.f, 14.f), F(0.f, 6.f), ring);
    }
    // moons
    for (int i = 0, n = R(0, 3); i < n; i++) {
        const auto& pal = PAL[R(0, 7)];
        pixelPlanet(va, {F(60.f, W - 60.f), F(60.f, H - 60.f)}, F(6.f, 14.f), 2.f, dimC(pal[0]), dimC(pal[1]), dimC(pal[2]), 2.f, 0.f, sf::Color::Transparent);
    }
    // a comet crawling across the whole wave
    if (R(0, 9) < 3) {
        sf::Vector2f a{F(-200.f, W + 200.f), -60.f}, b{F(-200.f, W + 200.f), H + 60.f};
        float t = std::fmod((m_time - m_bgT0) / 45.f + F(0.f, 1.f), 1.f);
        sf::Vector2f p = a + (b - a) * t, d = norm(b - a);
        gfx::line(va, p, p - d * 90.f, 3.f, sf::Color(200, 230, 255, u8(110 * fade)), sf::Color(120, 160, 255, 0));
        gfx::rect(va, p - sf::Vector2f{2.f, 2.f}, {4.f, 4.f}, sf::Color(230, 245, 255, u8(160 * fade)));
    }
    m_scene.draw(va);
}
