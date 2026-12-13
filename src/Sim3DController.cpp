#include "Sim3DController.h"

#include "Voxel3DInstancing.h"
#include "core/GravnerGriffeath3DModel.h"
#include "core/Reiter3DModel.h"

#include <QVariantMap>
#include <algorithm>
#include <cmath>

namespace {
constexpr int kReiter3DRadius = 48;
constexpr int kReiter3DLayers = 49;
constexpr int kGG3DRadius = 60;
constexpr int kGG3DLayers = 41;
}

Sim3DController::Sim3DController(QObject *parent)
    : QObject(parent), instancing_(std::make_unique<Voxel3DInstancing>()) {
    models_.push_back(std::make_unique<Reiter3DModel>(kReiter3DRadius, kReiter3DLayers));
    models_.push_back(std::make_unique<GravnerGriffeath3DModel>(kGG3DRadius, kGG3DLayers));
    instancing_->setModel(model());

    timer_.setInterval(40);
    connect(&timer_, &QTimer::timeout, this, &Sim3DController::advance);
    refreshMesh();
}

Sim3DController::~Sim3DController() = default;

Crystal3DModel *Sim3DController::model() const {
    return models_[modelIndex_].get();
}

QQuick3DInstancing *Sim3DController::instancingObject() const {
    return instancing_.get();
}

QStringList Sim3DController::modelNames() const {
    QStringList names;
    for (const auto &m : models_)
        names << QString::fromUtf8(m->name());
    return names;
}

QVariantList Sim3DController::params() const {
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

QStringList Sim3DController::presetNames() const {
    QStringList names;
    for (const auto &s : model()->presetNames())
        names << QString::fromUtf8(s.c_str());
    return names;
}

int Sim3DController::stepCount() const {
    return static_cast<int>(model()->stepCount());
}

void Sim3DController::setModelIndex(int i) {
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

void Sim3DController::setSpeed(int v) {
    const int clamped = std::clamp(v, 1, 10);
    if (speed_ == clamped) return;
    speed_ = clamped;
    emit speedChanged();
}

void Sim3DController::setParam(int index, double v) {
    if (!std::isfinite(v)) return;
    const auto specs = model()->params();
    if (index < 0 || index >= static_cast<int>(specs.size())) return;
    model()->setParam(index, std::clamp(v, specs[index].minV, specs[index].maxV));
}

void Sim3DController::applyPreset(int index) {
    if (index < 0 || index >= presetNames().size()) return;
    const bool wasRunning = timer_.isActive();
    timer_.stop();
    model()->applyPreset(index);
    resetCurrentModel();
    refreshMesh();
    emit modelChanged();
    emit stepped();
    if (wasRunning) emit runningChanged();
}

void Sim3DController::start() {
    if (!timer_.isActive()) { timer_.start(); emit runningChanged(); }
}
void Sim3DController::stop() {
    if (timer_.isActive()) { timer_.stop(); emit runningChanged(); }
}
void Sim3DController::resetCurrentModel() {
    const int initR = (modelIndex_ == 0) ? kReiter3DRadius : kGG3DRadius;
    if (model()->radius() != initR) {
        const auto specs = model()->params();
        const int st = model()->seedType();
        const int ss = model()->seedSize();
        if (modelIndex_ == 0)
            models_[modelIndex_] = std::make_unique<Reiter3DModel>(kReiter3DRadius, kReiter3DLayers);
        else
            models_[modelIndex_] = std::make_unique<GravnerGriffeath3DModel>(kGG3DRadius, kGG3DLayers);
        for (int i = 0; i < static_cast<int>(specs.size()); ++i)
            model()->setParam(i, specs[i].value);
        model()->setSeed(st, ss);
        instancing_->setModel(model());
    }
    model()->reset();
}

bool Sim3DController::handleBoundary() {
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

void Sim3DController::stepOnce() {
    model()->step();
    const bool stopped = handleBoundary();
    refreshMesh();
    emit stepped();
    if (stopped) emit runningChanged();
}
void Sim3DController::reset() {
    const bool wasRunning = timer_.isActive();
    timer_.stop();
    resetCurrentModel();
    refreshMesh();
    emit stepped();
    if (wasRunning) emit runningChanged();
}
void Sim3DController::advance() {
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

int Sim3DController::colorMode() const { return instancing_->colorMode; }

void Sim3DController::setColorMode(int v) {
    if (v < 0 || v >= colorModeNames().size()) return;
    if (instancing_->colorMode == v) return;
    instancing_->colorMode = v;
    refreshMesh();
    emit colorModeChanged();
}

void Sim3DController::setAutoExpand(bool v) {
    if (autoExpand_ == v) return;
    autoExpand_ = v;
    emit autoExpandChanged();
}

int Sim3DController::seedType() const { return model()->seedType(); }
int Sim3DController::seedSize() const { return model()->seedSize(); }

void Sim3DController::setSeedType(int v) {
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

void Sim3DController::setSeedSize(int v) {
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

int Sim3DController::growthPercent() const {
    const int R = model()->radius();
    if (R <= 0) return 0;
    return std::min(100, model()->grownRadius() * 100 / R);
}

bool Sim3DController::atBoundary() const {
    return model()->grownRadius() >= static_cast<int>(model()->radius() * 0.94);
}

bool Sim3DController::atCap() const {
    return model()->radius() >= capRadius_;
}
void Sim3DController::refreshMesh() {
    instancing_->refresh();
}
