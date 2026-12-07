#include "core/layers.h"

#include <utility>

namespace minipaint {

Layers::Layers(int width, int height) {
    layers_.push_back(Layer{Canvas(width, height)});
}

void Layers::set_active(int index) {
    if (index >= 0 && index < count()) {
        active_ = index;
    }
}

void Layers::add() {
    layers_.push_back(Layer{Canvas(width(), height(), kTransparent)});
    active_ = count() - 1;
}

void Layers::remove_top() {
    if (layers_.size() > 1) {
        remove(count() - 1);
    }
}

Layer Layers::remove(int index) {
    Layer removed = std::move(layers_[static_cast<std::size_t>(index)]);
    layers_.erase(layers_.begin() + index);
    if (active_ > index || (active_ == index && active_ > 0)) {
        --active_;
    }
    return removed;
}

void Layers::swap_with_above(int index) {
    std::swap(layers_[static_cast<std::size_t>(index)], layers_[static_cast<std::size_t>(index) + 1]);
    if (active_ == index) {
        active_ = index + 1;
    } else if (active_ == index + 1) {
        active_ = index;
    }
}

void Layers::insert(int index, Layer layer) {
    layers_.insert(layers_.begin() + index, std::move(layer));
    if (active_ >= index) {
        ++active_;
    }
}

Colour Layers::shown(int x, int y) const {
    if (!contains(x, y)) {
        return kTransparent;
    }
    return combined([&](int index) { return layer(index).row(y)[x]; });
}

Colour Layers::shown_with(int x, int y, Colour pixel) const {
    if (!contains(x, y)) {
        return kTransparent;
    }
    return combined([&](int index) { return index == active_ ? pixel : layer(index).row(y)[x]; });
}

}  // namespace minipaint
