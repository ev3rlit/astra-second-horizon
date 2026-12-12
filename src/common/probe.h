#pragma once
void checkPath() {
    float nearest = 1e6f, worst = 0;
    int last = -1;
    for (int i = 0; i <= 480; i++) {
        float t = i / 480.f;
        Camera c = take(t);
        V dest = take(t + .003f).o;
        float dist = len(dest - c.o);
        Hit h = trace(c.o, norm(dest - c.o), .00001f, dist);
        if (h.m >= 0) cerr << "intersection " << t << " m=" << h.m << " " << c.o << "\n";
        float close = 1e6f;
        for (float a : {-1.f, 0.f, 1.f})
            for (float b : {-1.f, 0.f, 1.f})
                for (float d : {-1.f, 0.f, 1.f}) {
                    if (!a && !b && !d) continue;
                    auto x = trace(c.o, norm(V(a, b, d)));
                    close = min(close, x.t);
                }
        if (close < nearest) nearest = close, worst = t;
        if (i % 48 == 0) cerr << t << " close " << close << " h " << c.o.y - terrain(c.o.x, c.o.z, 2) << "\n";
    }
    cerr << "min " << nearest << " at " << worst << "\n";
}
