#include "Sim3DController.h"

#include "Voxel3DInstancing.h"
#include "core/GravnerGriffeath3DModel.h"
#include "core/Reiter3DModel.h"

#include <QVariantMap>
#include <algorithm>

Sim3DController::Sim3DController(QObject *parent)
    : QObject(parent), instancing_(std::make_unique<Voxel3DInstancing>()) {
    models_.push_back(std::make_unique<Reiter3DModel>(48, 49));
    models_.push_back(std::make_unique<GravnerGriffeath3DModel>(60, 41));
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
    model()->reset();
    refreshMesh();
    emit modelChanged();
    emit seedChanged();
    emit stepped();
    if (wasRunning) emit runningChanged();
}

void Sim3DController::setSpeed(int v) {
    if (speed_ == v) return;
    speed_ = std::max(1, v);
    emit speedChanged();
}

void Sim3DController::setParam(int index, double v) {
    model()->setParam(index, v);
}

void Sim3DController::applyPreset(int index) {
    const bool wasRunning = timer_.isActive();
    timer_.stop();
    model()->applyPreset(index);
    model()->reset();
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
void Sim3DController::stepOnce() {
    model()->step(); refreshMesh(); emit stepped();
}
void Sim3DController::reset() {
    const bool wasRunning = timer_.isActive();
    timer_.stop();
    model()->reset(); refreshMesh(); emit stepped();
    if (wasRunning) emit runningChanged();
}
void Sim3DController::advance() {
    for (int i = 0; i < speed_; ++i) model()->step();
    bool stopped = false;
    if (atBoundary()) {
        const int R = model()->radius();
        if (autoExpand_ && R < capRadius_)
            model()->grow(std::min(capRadius_, R + expandStep_));
        else if (timer_.isActive()) {
            timer_.stop();
            stopped = true;
        }
    }
    refreshMesh();
    emit stepped();
    if (stopped) emit runningChanged();
}

int Sim3DController::colorMode() const { return instancing_->colorMode; }

void Sim3DController::setColorMode(int v) {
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
    if (model()->seedType() == v) return;
    timer_.stop();
    model()->setSeed(v, model()->seedSize());
    model()->reset();
    refreshMesh();
    emit seedChanged();
    emit stepped();
    emit runningChanged();
}

void Sim3DController::setSeedSize(int v) {
    if (model()->seedSize() == v) return;
    timer_.stop();
    model()->setSeed(model()->seedType(), v);
    model()->reset();
    refreshMesh();
    emit seedChanged();
    emit stepped();
    emit runningChanged();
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
