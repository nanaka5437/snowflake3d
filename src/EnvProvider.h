#pragma once

#include <QColor>
#include <QImage>
#include <QQuickImageProvider>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

// IBL 用のスタジオ風 equirectangular 環境マップを手続き生成する。
// HDR ファイルを同梱せずに、氷の屈折・反射が拾える環境を用意する。
// QML から  Texture { source: "image://env/studio" }  として参照する。
class EnvProvider : public QQuickImageProvider {
public:
    EnvProvider() : QQuickImageProvider(QQuickImageProvider::Image) {}

    QImage requestImage(const QString &, QSize *size,
                        const QSize &requested) override {
        constexpr double kPi = 3.14159265358979323846;
        constexpr int kMaxH = 2048;
        constexpr int kMaxW = 4096;

        int H = requested.height() > 0 ? std::min(requested.height(), kMaxH) : 512;
        int W = requested.width() > 0 ? std::min(requested.width(), kMaxW) : 1024;
        if (W < 2 * H) W = std::min(2 * H, kMaxW); // equirectangular は 2:1
        if (2 * H > W) H = std::max(1, W / 2);

        QImage img(W, H, QImage::Format_RGBA8888);
        if (img.isNull()) return {};

        // 縦グラデーション色(天頂 / 地平 / 地底)
        const QColor zenith(150, 178, 224);
        const QColor horizon(238, 244, 255);
        const QColor nadir(20, 28, 46);

        // ソフトボックス(氷面に鋭いハイライトを作る明点) — ループ外で事前計算
        struct BlobDef { double theta, phi, radius, gain; };
        const BlobDef defs[] = {
            {0.6, 0.55, 0.28, 1.6},
            {-1.7, 0.35, 0.20, 1.3},
            {2.5, 0.20, 0.16, 1.0},
        };
        struct PreBlob { double lx, ly, lz, cosR, invRange, gain; };
        std::vector<PreBlob> blobs;
        blobs.reserve(3);
        for (const auto &d : defs) {
            const double cosR = std::cos(d.radius);
            blobs.push_back({
                std::cos(d.phi) * std::cos(d.theta),
                std::sin(d.phi),
                std::cos(d.phi) * std::sin(d.theta),
                cosR,
                1.0 / std::max(1e-9, 1.0 - cosR),
                d.gain * 255.0,
            });
        }

        auto lerp = [](const QColor &a, const QColor &b, double t) {
            return QColor(int(a.red() + (b.red() - a.red()) * t),
                          int(a.green() + (b.green() - a.green()) * t),
                          int(a.blue() + (b.blue() - a.blue()) * t));
        };

        std::vector<double> cosT(W), sinT(W);
        for (int x = 0; x < W; ++x) {
            const double theta = ((x + 0.5) / W) * 2.0 * kPi - kPi;
            cosT[x] = std::cos(theta);
            sinT[x] = std::sin(theta);
        }

        for (int y = 0; y < H; ++y) {
            const double phi = (0.5 - (y + 0.5) / H) * kPi; // +π/2..-π/2 (ピクセル中心)
            const double t = phi / (kPi * 0.5);             // -1..1
            const QColor base =
                t >= 0 ? lerp(horizon, zenith, t) : lerp(horizon, nadir, -t);
            const double cosP = std::cos(phi);
            const double sinP = std::sin(phi);
            auto *row = reinterpret_cast<std::uint8_t *>(img.scanLine(y));

            for (int x = 0; x < W; ++x) {
                double r = base.red(), g = base.green(), b = base.blue();
                const double dx = cosP * cosT[x];
                const double dy = sinP;
                const double dz = cosP * sinT[x];

                for (const auto &bl : blobs) {
                    const double d = dx * bl.lx + dy * bl.ly + dz * bl.lz;
                    if (d > bl.cosR) {
                        const double k = (d - bl.cosR) * bl.invRange;
                        const double add = bl.gain * k * k;
                        r += add; g += add; b += add;
                    }
                }

                row[4 * x + 0] = static_cast<std::uint8_t>(std::clamp(int(r), 0, 255));
                row[4 * x + 1] = static_cast<std::uint8_t>(std::clamp(int(g), 0, 255));
                row[4 * x + 2] = static_cast<std::uint8_t>(std::clamp(int(b), 0, 255));
                row[4 * x + 3] = 255;
            }
        }

        if (size) *size = img.size();
        return img;
    }
};
