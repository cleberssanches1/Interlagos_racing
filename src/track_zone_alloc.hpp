#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <type_traits>
#include <utility>
#include <vector>

#include <srl.hpp>

template <typename T, SRL::Memory::Zone ZoneValue>
struct TrackZoneAllocator
{
    using value_type = T;
    using propagate_on_container_move_assignment = std::true_type;
    using is_always_equal = std::true_type;
    static constexpr SRL::Memory::Zone kZone = ZoneValue;

    TrackZoneAllocator() noexcept = default;

    template <typename U>
    TrackZoneAllocator(const TrackZoneAllocator<U, ZoneValue>&) noexcept {}

    T* allocate(std::size_t n)
    {
        if (n == 0) return nullptr;
        return static_cast<T*>(SRL::Memory::Malloc(n * sizeof(T), ZoneValue));
    }

    void deallocate(T* p, std::size_t) noexcept
    {
        SRL::Memory::Free(p);
    }

    template <typename U>
    struct rebind
    {
        using other = TrackZoneAllocator<U, ZoneValue>;
    };
};

template <typename T, typename U, SRL::Memory::Zone ZoneValue>
inline bool operator==(const TrackZoneAllocator<T, ZoneValue>&,
                       const TrackZoneAllocator<U, ZoneValue>&) noexcept
{
    return true;
}

template <typename T, typename U, SRL::Memory::Zone ZoneValue>
inline bool operator!=(const TrackZoneAllocator<T, ZoneValue>&,
                       const TrackZoneAllocator<U, ZoneValue>&) noexcept
{
    return false;
}

// This GCC lays a zone vector out as three pointers: start, finish, end.
// One body relocates every element size. Nested vectors are moved by copying
// their pointers and freeing the old buffer without running destructors.
bool RelocateZoneVectorStorage(void* vectorObject,
                               size_t elemSize,
                               size_t keepCapacityElements,
                               bool aggressive,
                               size_t lwrFreeHint,
                               bool checkLwr,
                               bool emptyOnly,
                               size_t minSlackBytes,
                               SRL::Memory::Zone zone);

// One growth body for the integer slot vectors. Layout matches the three
// pointers RelocateZoneVectorStorage already rewrites.
enum class TrivialVecOp : uint8_t
{
    AssignFill = 0,
    AssignRange,
    ResizeDefault,
    ResizeFill,
    Reserve,
    Push
};

bool TrivialZoneVectorOp(void* vectorObject,
                         size_t elemSize,
                         size_t count,
                         const void* src,
                         TrivialVecOp op,
                         SRL::Memory::Zone zone);

template <typename T, SRL::Memory::Zone ZoneValue>
struct TrivialZoneVector
{
    static_assert(std::is_trivially_copyable<T>::value, "trivial zone element");

    struct allocator_type
    {
        using value_type = T;
        static constexpr SRL::Memory::Zone kZone = ZoneValue;
    };
    using value_type = T;
    using size_type = size_t;
    using difference_type = ptrdiff_t;
    using reference = T&;
    using const_reference = const T&;
    using pointer = T*;
    using const_pointer = const T*;
    using iterator = T*;
    using const_iterator = const T*;

    TrivialZoneVector() = default;
    explicit TrivialZoneVector(size_t n) { resize(n); }
    TrivialZoneVector(size_t n, const T& value) { assign(n, value); }
    template <typename It, typename = std::enable_if_t<!std::is_integral<It>::value>>
    TrivialZoneVector(It first, It last) { assign(first, last); }

    TrivialZoneVector(const TrivialZoneVector& other) { assign(other.begin(), other.end()); }
    TrivialZoneVector& operator=(const TrivialZoneVector& other)
    {
        if (this != &other) assign(other.begin(), other.end());
        return *this;
    }
    TrivialZoneVector(TrivialZoneVector&& other) noexcept
        : start_(other.start_), finish_(other.finish_), end_(other.end_)
    {
        other.start_ = other.finish_ = other.end_ = nullptr;
    }
    TrivialZoneVector& operator=(TrivialZoneVector&& other) noexcept
    {
        if (this != &other)
        {
            if (start_ != nullptr) SRL::Memory::Free(start_);
            start_ = other.start_;
            finish_ = other.finish_;
            end_ = other.end_;
            other.start_ = other.finish_ = other.end_ = nullptr;
        }
        return *this;
    }
    ~TrivialZoneVector()
    {
        if (start_ != nullptr) SRL::Memory::Free(start_);
    }

    T* begin() { return start_; }
    T* end() { return finish_; }
    const T* begin() const { return start_; }
    const T* end() const { return finish_; }
    const T* cbegin() const { return start_; }
    const T* cend() const { return finish_; }
    T* data() { return start_; }
    const T* data() const { return start_; }

    size_t size() const { return start_ == nullptr ? 0u : static_cast<size_t>(finish_ - start_); }
    size_t capacity() const { return start_ == nullptr ? 0u : static_cast<size_t>(end_ - start_); }
    bool empty() const { return finish_ == start_; }
    T& operator[](size_t index) { return start_[index]; }
    const T& operator[](size_t index) const { return start_[index]; }
    T& front() { return *start_; }
    const T& front() const { return *start_; }
    T& back() { return *(finish_ - 1); }
    const T& back() const { return *(finish_ - 1); }

    void clear() noexcept { finish_ = start_; }
    void swap(TrivialZoneVector& other) noexcept
    {
        T* start = start_;
        T* finish = finish_;
        T* end = end_;
        start_ = other.start_;
        finish_ = other.finish_;
        end_ = other.end_;
        other.start_ = start;
        other.finish_ = finish;
        other.end_ = end;
    }

    void reserve(size_t n)
    {
        TrivialZoneVectorOp(this, sizeof(T), n, nullptr, TrivialVecOp::Reserve, ZoneValue);
    }
    void resize(size_t n)
    {
        TrivialZoneVectorOp(this, sizeof(T), n, nullptr, TrivialVecOp::ResizeDefault, ZoneValue);
    }
    void resize(size_t n, const T& value)
    {
        T copy = value;
        TrivialZoneVectorOp(this, sizeof(T), n, &copy, TrivialVecOp::ResizeFill, ZoneValue);
    }
    void assign(size_t n, const T& value)
    {
        T copy = value;
        TrivialZoneVectorOp(this, sizeof(T), n, &copy, TrivialVecOp::AssignFill, ZoneValue);
    }
    template <typename It, typename = std::enable_if_t<!std::is_integral<It>::value>>
    void assign(It first, It last)
    {
        const T* src = std::to_address(first);
        const size_t n = static_cast<size_t>(last - first);
        TrivialZoneVectorOp(this, sizeof(T), n, src, TrivialVecOp::AssignRange, ZoneValue);
    }
    void push_back(const T& value)
    {
        T copy = value;
        TrivialZoneVectorOp(this, sizeof(T), 1u, &copy, TrivialVecOp::Push, ZoneValue);
    }
    template <typename... Args>
    T& emplace_back(Args&&... args)
    {
        T copy(std::forward<Args>(args)...);
        push_back(copy);
        return *(finish_ - 1);
    }
    void pop_back()
    {
        if (finish_ != start_) --finish_;
    }

private:
    T* start_ = nullptr;
    T* finish_ = nullptr;
    T* end_ = nullptr;
};

template <typename T>
using TrackLowWorkVectorBase =
    std::vector<T, TrackZoneAllocator<T, SRL::Memory::Zone::LWRam>>;

template <typename T>
using TrackHighWorkVectorBase =
    std::vector<T, TrackZoneAllocator<T, SRL::Memory::Zone::HWRam>>;
