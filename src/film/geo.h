#pragma once
RTCDevice device;
RTCScene scene;
enum Material {
    LAND,
    ROCK,
    BASALT,
    PLATE,
    STEEL,
    BRASS,
    RIB,
    SLIT,
    THREAD,
    LIT,
    VOIDMAT,
    EMBERS,
    CABLE,
    ICE,
    GATELIGHT
};
struct Face {
    unsigned a, b, c;
    int mat;
};
struct Vertex {
    V p;
    V n = V(0);
    float ao = 1;
};
thread_local float phaseS = .5f;
bool movingBlur() {
    return shot == 5 || shot == 6;
}
vector<Vertex> closeVerts;
struct Mesh {
    vector<Vertex> v;
    vector<Face> f;
    int add(V p) {
        v.push_back({p});
        return v.size() - 1;
    }
    void tri(int a, int b, int c, int m) { f.push_back({(unsigned)a, (unsigned)b, (unsigned)c, m}); }
    void quad(int a, int b, int c, int d, int m) {
        tri(a, b, c, m);
        tri(a, c, d, m);
    }
    void join(int a, int b, int n, int m) {
        for (int j = 0; j < n; j++)
            quad(a + j, a + (j + 1) % n, b + (j + 1) % n, b + j, m);
    }
    void cap(int a, int n, int m) {
        for (int j = 2; j < n; j++)
            tri(a, a + j - 1, a + j, m);
    }
    int square(V p, V x, V y) {
        int a = add(p - x - y);
        add(p + x - y);
        add(p + x + y);
        add(p - x + y);
        return a;
    }
    void beam(V p, V q, V x, V y, int m, float tx = 1, float ty = 1) {
        int a = square(p, x, y), b = square(q, x * tx, y * ty);
        join(a, b, 4, m);
        quad(a, a + 1, a + 2, a + 3, m);
        quad(b, b + 1, b + 2, b + 3, m);
    }
    void box(V p, V x, V y, V z, int m) { beam(p - z, p + z, x, y, m); }
    void rod(V a, V b, float r, int m, int n = 6, float r2 = -1) {
        V z = norm(b - a), x = norm(cross(z, abs(z.y) < .95f ? Y : X)), y = cross(z, x);
        int start = v.size();
        for (int k = 0; k < 2; k++) {
            for (int i = 0; i < n; i++) {
                float t = tau * i / n;
                add((k ? b : a) + (x * cosf(t) + y * sinf(t)) * ((k && r2 >= 0) ? r2 : r));
            }
            cap(start + k * n, n, m);
        }
        join(start, start + n, n, m);
    }
    void uvball(V o, float r, int n, int m) {
        for (int j = 0; j <= n / 2; j++) {
            int a = v.size();
            for (int i = 0; i < n; i++) {
                V d = rotY(rotX(Z, tau * j / n - pi / 2), tau * i / n);
                add(o + d * r);
                v.back().n = d;
            }
            if (j) join(a - n, a, n, m);
        }
    }
    void normals() {
        for (auto t : f) {
            V n = cross(v[t.b].p - v[t.a].p, v[t.c].p - v[t.a].p);
            if (n.y < 0) n = -n;
            v[t.a].n += n;
            v[t.b].n += n;
            v[t.c].n += n;
        }
        for (auto &a : v)
            a.n = norm(a.n);
    }
    void commit(int id) {
        if (!f.size()) return;
        RTCGeometry g = rtcNewGeometry(device, RTC_GEOMETRY_TYPE_TRIANGLE);
        if (id == 5 && movingBlur()) {
            closeVerts = v;
            rtcSetGeometryTimeStepCount(g, 2);
            rtcSetSharedGeometryBuffer(g, RTC_BUFFER_TYPE_VERTEX, 1, RTC_FORMAT_FLOAT3, closeVerts.data(), 0,
                                       sizeof(Vertex), v.size());
        }
        rtcSetSharedGeometryBuffer(g, RTC_BUFFER_TYPE_VERTEX, 0, RTC_FORMAT_FLOAT3, v.data(), 0, sizeof(Vertex),
                                   v.size());
        rtcSetSharedGeometryBuffer(g, RTC_BUFFER_TYPE_INDEX, 0, RTC_FORMAT_UINT3, f.data(), 0, sizeof(Face),
                                   f.size());
        rtcCommitGeometry(g);
        rtcAttachGeometryByID(scene, g, id);
        rtcReleaseGeometry(g);
        cerr << "mesh " << id << " tris " << f.size() << "\n";
    }
} geo[6];
Mesh &land = geo[0], &arch = geo[1], &rocks = geo[2], &orb = geo[3], &mobile = geo[5];
RTCRay ray(V p, V d, float near, float far) {
    return {p.x, p.y, p.z, near, d.x, d.y, d.z, phaseS, far, ~0u, 0, 0};
}
bool occluded(V p, V d, float far = 500000, float near = .01f) {
    RTCRay r = ray(p, d, near, far);
    rtcOccluded1(scene, &r);
    return r.tfar < 0;
}
struct Hit {
    float t = 1.e6;
    V n, ng;
    float ao = 1;
    int m = -1;
    unsigned id;
    unsigned mesh;
};
Hit trace(V p, V d, float near = .01f, float far = 500000) {
    RTCRayHit r;
    r.ray = ray(p, d, near, far);
    r.hit.geomID = RTC_INVALID_GEOMETRY_ID;
    rtcIntersect1(scene, &r);
    Hit h;
    if (r.hit.geomID != RTC_INVALID_GEOMETRY_ID) {
        h.t = r.ray.tfar;
        auto &g = geo[r.hit.geomID];
        auto &face = g.f[r.hit.primID];
        h.ng = norm(V(r.hit.Ng_x, r.hit.Ng_y, r.hit.Ng_z));
        h.mesh = r.hit.geomID;
        h.m = face.mat;
        h.id = r.hit.primID;
        if (dot(h.ng, d) > 0) h.ng = -h.ng;
        h.n = h.ng;
        if (h.m == LAND || h.m == VOIDMAT || h.m == ROCK) {
            auto &a = g.v[face.a];
            auto &b = g.v[face.b];
            auto &c = g.v[face.c];
            float u = r.hit.u, v = r.hit.v;
            h.n = norm(a.n * (1 - u - v) + b.n * u + c.n * v);
            if (h.m == ROCK) h.n = norm(mix(h.ng, h.n, .67f));
            h.ao = a.ao * (1 - u - v) + b.ao * u + c.ao * v;
        }
    }
    return h;
}
void commit() {
    scene = rtcNewScene(device);
    bool still = shot != 0 && (shot < 5 || shot > 7);
    rtcSetSceneFlags(scene, (RTCSceneFlags)(RTC_SCENE_FLAG_ROBUST | (still ? 0 : RTC_SCENE_FLAG_DYNAMIC)));
    if (still) rtcSetSceneBuildQuality(scene, RTC_BUILD_QUALITY_HIGH);
    for (int i = 0; i < 6; i++)
        geo[i].commit(i);
    rtcCommitScene(scene);
    timer("bvh");
}
