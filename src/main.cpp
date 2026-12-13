#include <QGuiApplication>
#include <QIcon>

#ifdef Q_OS_WASM
#include <QFont>
#include <QFontDatabase>
#include <QScreen>
#endif
#include <QImage>
#include <QPointer>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QTimer>
#include <algorithm>
#include <cmath>

#include "EnvProvider.h"
#include "HexPrismGeometry.h"
#include "Sim3DController.h"
#include "SimController.h"

static QString argVal(const QStringList &a, const QString &key,
                      const QString &def) {
    const int i = a.indexOf(key);
    if (i >= 0 && i + 1 < a.size() && !a[i + 1].startsWith(QStringLiteral("--")))
        return a[i + 1];
    return def;
}

#ifdef Q_OS_WASM
// Qt for WebAssembly は DejaVu しか同梱していないので、そのままでは UI の日本語が
// 豆腐になる。UI で使う文字だけに絞ったフォントを読み込む
// (resources/fonts/、tools/subset_font.py で生成)。
static void loadJapaneseFont(QGuiApplication &app) {
    const int id = QFontDatabase::addApplicationFont(
        QStringLiteral(":/fonts/NotoSansJP-subset.ttf"));
    if (id < 0) {
        qWarning("failed to load the bundled Japanese font");
        return;
    }
    const QStringList families = QFontDatabase::applicationFontFamilies(id);
    if (families.isEmpty())
        return;

    QFont font = app.font();
    font.setFamily(families.first());
    app.setFont(font);
}
#endif

int main(int argc, char *argv[]) {
    QGuiApplication app(argc, argv);
    app.setApplicationName("Snowflake3D");
    app.setWindowIcon(QIcon(QStringLiteral(":/icons/Snowflake3D.png"))); // タイトルバー / Linux のタスクバー
#ifdef Q_OS_WASM
    loadJapaneseFont(app);
#endif
    QQuickStyle::setStyle("Basic"); // カスタマイズ可能なスタイル

    SimController sim;
    Sim3DController sim3d;
    HexPrismGeometry hexPrism; // インスタンシングの基本メッシュ

    QQmlApplicationEngine engine;
    engine.addImageProvider("env", new EnvProvider); // IBL 環境マップ(所有権は engine)
    engine.rootContext()->setContextProperty("sim", &sim);
    engine.rootContext()->setContextProperty("sim3d", &sim3d);
    engine.rootContext()->setContextProperty("hexPrism", &hexPrism);
#ifdef Q_OS_WASM
    engine.rootContext()->setContextProperty("isWasm", true);
#else
    engine.rootContext()->setContextProperty("isWasm", false);
#endif
    engine.loadFromModule("SnowflakeApp", "Main");

    if (engine.rootObjects().isEmpty())
        return -1;

#ifdef Q_OS_WASM
    // ブラウザの表示領域いっぱいに広げ、リサイズにも追従する
    // (Qt for WebAssembly はウィンドウを自動では追従させない)。
    if (auto *win = qobject_cast<QQuickWindow *>(engine.rootObjects().first())) {
        if (QScreen *screen = app.primaryScreen()) {
            win->setGeometry(screen->geometry());
            QObject::connect(screen, &QScreen::geometryChanged, win,
                             [win](const QRect &g) { win->setGeometry(g); });
        }
    }
#endif

    // --- スクリーンショット用キャプチャモード(README/docs 生成) ---
    //   --shot <out.png> [--mode 2d|3d] [--model N] [--preset N]
    //                    [--steps K] [--tilt deg] [--cam dist]
    const QStringList args = app.arguments();
    const int shotIdx = args.indexOf("--shot");
    if (shotIdx >= 0 && shotIdx + 1 < args.size() &&
        !args[shotIdx + 1].startsWith(QStringLiteral("--"))) {
        const QString out = args[shotIdx + 1];
        const QString mode = argVal(args, "--mode", "2d");
        bool ok = false;
        const int parsedModel = argVal(args, "--model", "1").toInt(&ok);
        const int model = ok ? parsedModel : 1;
        const int parsedPreset = argVal(args, "--preset", "2").toInt(&ok);
        const int preset = ok ? parsedPreset : 2;
        const int parsedSteps = argVal(args, "--steps", "600").toInt(&ok);
        const int steps = std::max(0, ok ? parsedSteps : 600);
        const qreal parsedTilt = argVal(args, "--tilt", "0").toDouble(&ok);
        const qreal tilt = (ok && std::isfinite(parsedTilt)) ? parsedTilt : 0.0;
        const qreal parsedCam = argVal(args, "--cam", "650").toDouble(&ok);
        const qreal cam = (ok && std::isfinite(parsedCam) && parsedCam > 0.0)
                              ? parsedCam : 650.0;
        const int parsedColor = argVal(args, "--color", "0").toInt(&ok);
        const int color = ok ? parsedColor : 0;

        QObject *root = engine.rootObjects().first();
        QQuickWindow *w = qobject_cast<QQuickWindow *>(root);
        if (!w) {
            qWarning("--shot requires a QQuickWindow root object");
            return -1;
        }
        QPointer<QQuickWindow> pw(w);

        QTimer::singleShot(700, w, [pw, out, mode, model, preset, steps, tilt,
                                    cam, color, &sim, &sim3d, &app]() {
            if (!pw) return;
            pw->setProperty("hidePanel", true);
            pw->setProperty("sceneTilt", tilt);
            pw->setProperty("camDistance", cam);
            if (mode == "3d") {
                pw->setProperty("mode3d", true);
                sim.stop();
                sim3d.setModelIndex(model);
                sim3d.applyPreset(preset);
                sim3d.setColorMode(color);
                for (int i = 0; i < steps; ++i) sim3d.stepOnce();
            } else {
                pw->setProperty("mode3d", false);
                sim3d.stop();
                sim.setModelIndex(model);
                sim.applyPreset(preset);
                sim.setColorMode(color);
                for (int i = 0; i < steps; ++i) sim.stepOnce();
            }
            // 数フレーム描画させてからグラブ
            QTimer::singleShot(400, pw.data(), [pw, out, &app]() {
                if (!pw) { app.exit(1); return; }
                const QImage img = pw->grabWindow();
                if (!img.isNull() && img.save(out)) {
                    qInfo("saved %s", qPrintable(out));
                    app.exit(0);
                } else {
                    qWarning("failed to save %s", qPrintable(out));
                    app.exit(1);
                }
            });
        });
    }

    return app.exec();
}
