// Lomax Widescreen - filtry na karcie graficznej (wspolne dla OpenGL i Vulkan) - Herbaciarz
// Wejscie: uv w ukladzie tekstury (0..S/T), SRC = (szer. obrazu, wys. obrazu, szer. tekstury, wys. tekstury),
// DST = (szer. wyjscia, wys. wyjscia, tryb, wygladzanie). Tryb: 0 bez filtra, 1 linie, 2 CRT, 3 ostre wygladzanie.
// Probkowanie zawsze dwuliniowe - wspolrzedne ustawiamy tak, by uzyskac wlasciwy efekt.

vec3 fetch_px(vec2 px) {                 // srodek tekseli w pikselach obrazu
    return TEX((floor(px) + 0.5) / SRC.zw).rgb;
}

vec3 sharp(vec2 px) {                    // "sharp bilinear": rowne piksele, gladkie krawedzie
    vec2 sc = max(floor(DST.xy / SRC.xy), vec2(1.0));
    vec2 t = floor(px);
    vec2 f = px - t - 0.5;
    vec2 reg = 0.5 - 0.5 / sc;
    vec2 f2 = (f - clamp(f, -reg, reg)) * sc + 0.5;
    return TEX((t + f2) / SRC.zw).rgb;
}

vec3 scan_row(vec2 px, float soft) {     // linie: jasnosc zalezna od odleglosci od srodka wiersza
    float fy = fract(px.y) - 0.5;
    vec3 c = soft > 0.5 ? sharp(vec2(px.x, floor(px.y) + 0.5)) : fetch_px(px);
    float lum = dot(c, vec3(0.3, 0.6, 0.1));
    float w = mix(0.30, 0.18, lum);                       // jasne wiersze szersze (jak w kineskopie)
    float b = exp(-fy * fy / (2.0 * w * w));
    return c * b;
}

vec3 shade(vec2 uv) {
    vec2 px = uv * SRC.zw;               // piksele obrazu
    float mode = DST.z;
    if (mode < 0.5) {
        if (DST.w > 0.5) return TEX(uv).rgb;               // wygladzanie
        return fetch_px(px);
    }
    if (mode < 1.5) {                    // Scanlines
        return scan_row(px, DST.w) * 1.35;
    }
    if (mode < 2.5) {                    // CRT
        vec2 q = px / SRC.xy * 2.0 - 1.0;                  // -1..1
        q *= 1.0 + vec2(q.y * q.y * 0.035, q.x * q.x * 0.045);
        if (abs(q.x) > 1.0 || abs(q.y) > 1.0) return vec3(0.0);
        vec2 p2 = (q * 0.5 + 0.5) * SRC.xy;
        vec3 c = scan_row(p2, 1.0);
        float m = mod(FRAGX, 3.0);                         // maska RGB (apertura)
        vec3 mask = m < 1.0 ? vec3(1.0, 0.72, 0.72) : (m < 2.0 ? vec3(0.72, 1.0, 0.72) : vec3(0.72, 0.72, 1.0));
        c *= mask * 1.55;
        vec2 v = q * q;
        c *= 1.0 - 0.35 * (v.x * v.y + 0.25 * (v.x + v.y)); // winieta
        return pow(clamp(c, 0.0, 1.0), vec3(0.95));
    }
    return sharp(px);                    // Sharp
}
