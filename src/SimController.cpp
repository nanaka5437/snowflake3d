#include "SimController.h"

#include "MeshBuilder.h"
#include "SnowflakeInstancing.h"
#include "core/GravnerGriffeathModel.h"
#include "core/ReiterModel.h"

#include <QDataStream>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QVariantMap>
#include <QVector3D>
#include <algorithm>
#include <cmath>
#include <limits>
#include <vector>

namespace {
constexpr int kInitialRadius2D = 160;
constexpr qint64 kMaxConfigBytes = 1024 * 1024;
}

SimController::SimController(QObject *parent)
    : QObject(parent), instancing_(std::make_unique<SnowflakeInstancing>()) {
    constexpr int kRadius = kInitialRadius2D;
    models_.push_back(std::make_unique<ReiterModel>(kRadius));
    models_.push_back(std::make_unique<GravnerGriffeathModel>(kRadius));
    instancing_->setModel(model());

    timer_.setInterval(33); // ~30 fps
    connect(&timer_, &QTimer::timeout, this, &SimController::advance);
    refreshMesh();
}

SimController::~SimController() = default;

CrystalModel *SimController::model() const {
    return models_[modelIndex_].get();
}

QQuick3DInstancing *SimController::instancingObject() const {
    return instancing_.get();
}

QStringList SimController::modelNames() const {
    QStringList names;
    for (const auto &m : models_)
        names << QString::fromUtf8(m->name());
    return names;
}

QVariantList SimController::params() const {
    QVariantList list;
    const auto specs = model()->params();
    for (int i = 0; i < static_cast<int>(specs.size()); ++i) {
        const auto &p = specs[i];
        QVariantMap m;
        m["index"] = i;
        m["name"] = QString::fromUtf8(p.name.c_str());
        m["min"] = p.minV;
        m["max"] = p.maxV;
        m["value"] = p.value;
        m["decimals"] = p.decimals;
        m["needsReset"] = p.needsReset;
        list << m;
    }
    return list;
}

QStringList SimController::presetNames() const {
    QStringList names;
    for (const auto &s : model()->presetNames())
        names << QString::fromUtf8(s.c_str());
    return names;
}

double SimController::thickness() const { return instancing_->heightScale; }

int SimController::stepCount() const {
    return static_cast<int>(model()->stepCount());
}

void SimController::setModelIndex(int i) {
    if (i < 0 || i >= static_cast<int>(models_.size()) || i == modelIndex_)
        return;
    const bool wasRunning = timer_.isActive();
    timer_.stop();
    modelIndex_ = i;
    instancing_->setModel(model());
    resetCurrentModel();
    refreshMesh();
    emit modelChanged();
    emit seedChanged();
    emit stepped();
    if (wasRunning) emit runningChanged();
}

void SimController::setThickness(double v) {
    if (!std::isfinite(v)) return;
    v = std::clamp(v, 1.0, 20.0);
    if (instancing_->heightScale == v) return;
    instancing_->heightScale = v;
    emit thicknessChanged();
    refreshMesh();
}

void SimController::setSpeed(int stepsPerTick) {
    const int clamped = std::clamp(stepsPerTick, 1, 20);
    if (speed_ == clamped) return;
    speed_ = clamped;
    emit speedChanged();
}

void SimController::setParam(int index, double v) {
    if (!std::isfinite(v)) return;
    const auto specs = model()->params();
    if (index < 0 || index >= static_cast<int>(specs.size())) return;
    model()->setParam(index, std::clamp(v, specs[index].minV, specs[index].maxV));
}

void SimController::applyPreset(int index) {
    if (index < 0 || index >= presetNames().size()) return;
    const bool wasRunning = timer_.isActive();
    timer_.stop();
    model()->applyPreset(index);
    resetCurrentModel();
    refreshMesh();
    emit modelChanged(); // パラメータ値の再読込
    emit stepped();
    if (wasRunning) emit runningChanged();
}

void SimController::start() {
    if (!timer_.isActive()) { timer_.start(); emit runningChanged(); }
}

void SimController::stop() {
    if (timer_.isActive()) { timer_.stop(); emit runningChanged(); }
}

void SimController::resetCurrentModel() {
    if (model()->radius() != kInitialRadius2D) {
        const auto specs = model()->params();
        const int st = model()->seedType();
        const int ss = model()->seedSize();
        if (modelIndex_ == 0)
            models_[modelIndex_] = std::make_unique<ReiterModel>(kInitialRadius2D);
        else
            models_[modelIndex_] = std::make_unique<GravnerGriffeathModel>(kInitialRadius2D);
        for (int i = 0; i < static_cast<int>(specs.size()); ++i)
            model()->setParam(i, specs[i].value);
        model()->setSeed(st, ss);
        instancing_->setModel(model());
    }
    model()->reset();
}

bool SimController::handleBoundary() {
    if (!atBoundary()) return false;
    const int R = model()->radius();
    if (autoExpand_ && R < capRadius_) {
        model()->grow(std::min(capRadius_, R + expandStep_));
        return false;
    }
    if (timer_.isActive()) {
        timer_.stop();
        return true;
    }
    return false;
}

void SimController::stepOnce() {
    model()->step();
    const bool stopped = handleBoundary();
    refreshMesh();
    emit stepped();
    if (stopped) emit runningChanged();
}

void SimController::reset() {
    const bool wasRunning = timer_.isActive();
    timer_.stop();
    resetCurrentModel();
    refreshMesh();
    emit stepped();
    if (wasRunning) emit runningChanged();
}

void SimController::advance() {
    bool stopped = false;
    for (int i = 0; i < speed_; ++i) {
        model()->step();
        if (handleBoundary()) {
            stopped = true;
            break;
        }
    }
    refreshMesh();
    emit stepped();
    if (stopped) emit runningChanged();
}

int SimController::colorMode() const { return instancing_->colorMode; }

void SimController::setColorMode(int v) {
    if (v < 0 || v >= colorModeNames().size()) return;
    if (instancing_->colorMode == v) return;
    instancing_->colorMode = v;
    refreshMesh();
    emit colorModeChanged();
}

void SimController::setAutoExpand(bool v) {
    if (autoExpand_ == v) return;
    autoExpand_ = v;
    emit autoExpandChanged();
}

int SimController::seedType() const { return model()->seedType(); }
int SimController::seedSize() const { return model()->seedSize(); }

void SimController::setSeedType(int v) {
    if (v < 0 || v >= seedNames().size()) return;
    if (model()->seedType() == v) return;
    const bool wasRunning = timer_.isActive();
    timer_.stop();
    model()->setSeed(v, model()->seedSize());
    resetCurrentModel();
    refreshMesh();
    emit seedChanged();
    emit stepped();
    if (wasRunning) emit runningChanged();
}

void SimController::setSeedSize(int v) {
    const int clamped = std::clamp(v, 1, std::max(1, model()->radius()));
    if (model()->seedSize() == clamped) return;
    const bool wasRunning = timer_.isActive();
    timer_.stop();
    model()->setSeed(model()->seedType(), clamped);
    resetCurrentModel();
    refreshMesh();
    emit seedChanged();
    emit stepped();
    if (wasRunning) emit runningChanged();
}

int SimController::growthPercent() const {
    const int R = model()->radius();
    if (R <= 0) return 0;
    return std::min(100, model()->grownRadius() * 100 / R);
}

bool SimController::atBoundary() const {
    return model()->grownRadius() >= static_cast<int>(model()->radius() * 0.94);
}

bool SimController::atCap() const {
    return model()->radius() >= capRadius_;
}

QString SimController::urlToLocalFile(const QUrl &fileUrl) const {
    return fileUrl.toLocalFile();
}

void SimController::refreshMesh() {
    instancing_->refresh();
}

bool SimController::saveConfig(const QUrl &fileUrl) {
    const QString path = fileUrl.toLocalFile();
    if (path.isEmpty()) return false;

    QJsonObject root;
    root["model"] = QString::fromUtf8(model()->name());
    root["modelIndex"] = modelIndex_;
    root["thickness"] = instancing_->heightScale;
    root["speed"] = speed_;

    QJsonObject params;
    for (const auto &p : model()->params())
        params[QString::fromUtf8(p.name.c_str())] = p.value;
    root["params"] = params;

    QFile f(path);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) return false;
    const QByteArray payload = QJsonDocument(root).toJson(QJsonDocument::Indented);
    const qint64 written = f.write(payload);
    const bool ok = (written == payload.size()) && f.flush() &&
                    (f.error() == QFileDevice::NoError);
    f.close();
    return ok;
}

bool SimController::loadConfig(const QUrl &fileUrl) {
    const QString path = fileUrl.toLocalFile();
    if (path.isEmpty()) return false;

    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) return false;
    if (f.size() > kMaxConfigBytes) return false;
    const QJsonDocument doc = QJsonDocument::fromJson(f.readAll());
    f.close();
    if (!doc.isObject()) return false;
    const QJsonObject root = doc.object();

    const bool wasRunning = timer_.isActive();
    timer_.stop();

    int mi = root.value("modelIndex").toInt(modelIndex_);
    if (mi < 0 || mi >= static_cast<int>(models_.size())) mi = modelIndex_;
    modelIndex_ = mi;
    instancing_->setModel(model());

    // パラメータを名前で突合して適用(範囲クランプ付き)
    const QJsonObject params = root.value("params").toObject();
    const auto specs = model()->params();
    for (int i = 0; i < static_cast<int>(specs.size()); ++i) {
        const QString key = QString::fromUtf8(specs[i].name.c_str());
        if (params.contains(key)) {
            const double val = params.value(key).toDouble(specs[i].value);
            if (std::isfinite(val))
                model()->setParam(i, std::clamp(val, specs[i].minV, specs[i].maxV));
        }
    }

    if (root.contains("thickness")) {
        const double t = root.value("thickness").toDouble(instancing_->heightScale);
        if (std::isfinite(t))
            instancing_->heightScale = std::clamp(t, 1.0, 20.0);
    }
    if (root.contains("speed"))
        speed_ = std::clamp(root.value("speed").toInt(speed_), 1, 20);

    resetCurrentModel();
    refreshMesh();
    emit modelChanged();
    emit seedChanged();
    emit thicknessChanged();
    emit speedChanged();
    emit stepped();
    if (wasRunning) emit runningChanged();
    return true;
}

bool SimController::exportStl(const QUrl &fileUrl) {
    const QString path = fileUrl.toLocalFile();
    if (path.isEmpty()) return false;

    struct Tri { QVector3D a, b, c; };
    std::vector<Tri> tris;
    buildSnowflakeMesh(*model(), instancing_->cellSize, instancing_->heightScale,
                       [&](const QVector3D &a, const QVector3D &b,
                           const QVector3D &c) { tris.push_back({a, b, c}); });

    if (tris.empty() || tris.size() > std::numeric_limits<quint32>::max())
        return false;

    QFile f(path);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) return false;

    char header[80] = {0};
    if (f.write(header, 80) != 80) { f.close(); return false; }
    QDataStream ds(&f);
    ds.setByteOrder(QDataStream::LittleEndian);
    ds.setFloatingPointPrecision(QDataStream::SinglePrecision);
    ds << static_cast<quint32>(tris.size());
    for (const auto &t : tris) {
        const QVector3D n =
            QVector3D::crossProduct(t.b - t.a, t.c - t.a).normalized();
        ds << n.x() << n.y() << n.z()
           << t.a.x() << t.a.y() << t.a.z()
           << t.b.x() << t.b.y() << t.b.z()
           << t.c.x() << t.c.y() << t.c.z()
           << static_cast<quint16>(0);
        if (ds.status() != QDataStream::Ok) { f.close(); return false; }
    }
    const bool ok = (ds.status() == QDataStream::Ok) && f.flush() &&
                    (f.error() == QFileDevice::NoError);
    f.close();
    return ok;
}
