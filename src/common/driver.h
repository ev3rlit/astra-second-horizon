#pragma once

// Both renderers share one frame layout. Offsets are local to the numbered shot.
int parse(const char *text, int lo, int hi) {
    errno = 0;
    char *end = nullptr;
    long value = strtol(text, &end, 10);
    if (errno || end == text || *end != '\0' || value < lo || value > hi)
        throw invalid_argument(string("Unexpected number: ") + text);
    return static_cast<int>(value);
}

void onDeviceError(void *, RTCError error, const char *detail) {
    fprintf(stderr, "Embree error %d: %s\n", int(error), detail ? detail : "no detail");
    fflush(stderr);
    std::abort();
}

int runRenderer(int argc, char **argv) {
    t0 = omp_get_wtime();
    if (argc != 9 && !(argc == 2 && string(argv[1]) == "--check")) {
        cerr << "Usage: renderer SHOT WIDTH SPP QUALITY BEGIN END STRIDE DIRECTORY\n";
        return 2;
    }
    int threads = omp_get_max_threads();
    if (auto *e = getenv("ASTRA_THREADS")) threads = parse(e, 1, 1024);
    omp_set_dynamic(0);
    omp_set_num_threads(threads);
    device = rtcNewDevice(("threads=" + to_string(threads)).c_str());
    if (!device) throw runtime_error("Embree could not initialize the CPU device");
    rtcSetDeviceErrorFunction(device, onDeviceError, nullptr);
    cerr << "Embree " << rtcGetDeviceProperty(device, RTC_DEVICE_PROPERTY_VERSION) << " / " << threads
         << " threads\n";
    if (argc == 2) {
        // Startup test only. A single test triangle, no film frames.
        int checked = 0;
#pragma omp parallel reduction(+ : checked)
        {
            checked++;
        }
        if (checked != threads) throw runtime_error("Unexpected OpenMP thread count");
        if (rtcGetDeviceProperty(device, RTC_DEVICE_PROPERTY_VERSION_MAJOR) != 4)
            throw runtime_error("Embree 4 required");
        checkTriangle();
        return 0;
    }
    shot = parse(argv[1], shoreline ? 0 : 1, shoreline ? 0 : 8);
    W = parse(argv[2], 96, 8192);
    H = int(roundf(W / 2.4f / 2) * 2);
    spp = parse(argv[3], 1, 256);
    Q = parse(argv[4], 0, 1);
    const int length = int(duration[shot] * 24);
    const int first = parse(argv[5], 0, length - 1);
    const int end = parse(argv[6], first + 1, length);
    const int stride = parse(argv[7], 1, length);
    const filesystem::path directory(argv[8]);
    filesystem::create_directories(directory);
    initnoise();
    initCloud();
    world();
    checkPath();
    for (int i = first; i < end; i += stride) {
        char leaf[64];
        snprintf(leaf, sizeof leaf, "%d_%04d.ppm", shot, i);
        auto file = directory / leaf;
        if (filesystem::exists(file)) continue;
        auto staging = file.string() + ".part";
        local = (float(i) + .5f) / float(length);
        timeS = local * duration[shot];
        frameID = shoreline ? int(roundf(timeS * 24)) : i + 1;
        cerr << "frame " << i << "\n";
        render();
        save(staging);
        filesystem::rename(staging, file);
        cout << "saved " << i << "\n" << flush;
    }
    return 0;
}

int main(int argc, char **argv) {
    int code = 0;
    try {
        code = runRenderer(argc, argv);
    } catch (const exception &e) {
        cerr << "Render error: " << e.what() << "\n";
        code = 1;
    }
    if (scene) rtcReleaseScene(scene);
    if (device) rtcReleaseDevice(device);
    return code;
}
