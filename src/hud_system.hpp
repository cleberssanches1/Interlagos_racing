#pragma once

#ifndef PERFORMANCE_TELEMETRY_ONLY
#define PERFORMANCE_TELEMETRY_ONLY 0
#endif

#include <cstdint>

#include <srl.hpp>

#include "hud_stats.hpp"
#include "minimap_system.hpp"
#include "speedometer_system.hpp"
#include "time_attack_hud.hpp"

class HudSystem
{
public:
    void SetSpeedometer(SpeedometerSystem* speedometer) { speedometer_ = speedometer; }
    void SetMinimap(MinimapSystem* minimap) { minimap_ = minimap; }
    bool HasTimeAttackImage() const
    {
        return speedometer_ && speedometer_->HasTimeAttackArt();
    }

    void UpdateMinimap(int32_t activeGroundSegmentId, int32_t carYawDeg)
    {
        if (minimap_) minimap_->UpdateSegment(activeGroundSegmentId, carYawDeg);
    }

    void BeginMinimapFrame()
    {
        if (minimap_) minimap_->BeginFrame();
    }

    void EndMinimapFrame()
    {
        if (minimap_) minimap_->EndFrame();
    }

    void UpdateNpcMinimap(uint8_t npcSlot, int32_t segmentId, int32_t yawDeg)
    {
        if (minimap_) minimap_->UpdateNpcSegment(npcSlot, segmentId, yawDeg);
    }

    void UpdateDrivetrain(int16_t speedKmh, int16_t engineRpm, char gear)
    {
        if (speedometer_) speedometer_->Update(speedKmh, engineRpm, gear);
    }

    void PresentTimeAttack(const TimeAttack::Session& session, uint32_t now)
    {
        if (speedometer_ && speedometer_->DrawTimeAttack(session, now)) return;
        // A missing/corrupt optional atlas must not hide the timing data.
        TimeAttack::Draw(session, now);
    }

    // Initialize HUD baseline model statistics.
    void Initialize(uint32_t faceCount,
                    uint32_t vertexCount,
                    uint32_t meshCount,
                    bool isSmooth,
                    const SRL::Math::Types::Vector3D& modelCenter,
                    const SRL::Math::Types::Vector3D& minV,
                    const SRL::Math::Types::Vector3D& maxV)
    {
        stats_.Init(faceCount, vertexCount, meshCount, isSmooth, modelCenter, minV, maxV);
    }

    // Update camera-facing HUD state each frame.
    void Update(const Camera::State& cameraState,
                const SRL::Math::Types::Vector3D& modelOffset,
                const SRL::Math::Types::Vector3D& cameraLocation,
                const SRL::Math::Types::Vector3D& carWorldPosition)
    {
        stats_.Update(cameraState, modelOffset, cameraLocation, carWorldPosition);
    }

    // Print periodic system memory and VDP1 usage logs.
    void PresentPeriodicFrameStats(uint32_t frameCounter,
                                   uint32_t vblankCounter,
                                   bool enableRuntimeStatsLogs,
                                   bool logTrack,
                                   bool logCar,
                                   uint32_t faceCount,
                                   uint32_t vertexCount,
                                   uint32_t submittedTrackFaces,
                                   uint32_t submittedCarFaces)
    {
        (void)vblankCounter;

        if (!enableRuntimeStatsLogs) return;

        const auto cartReport = SRL::Memory::CartRam::GetReport();
        const int32_t cartFree = static_cast<int32_t>(cartReport.FreeSize);
        const int32_t cartTotal = static_cast<int32_t>(cartReport.TotalSize);
        const int32_t cartUsed  = cartTotal - cartFree;
        const size_t vdp1HeapUsed = SRL::VDP1::GetUsedMemory();
        const size_t vdp1HeapFree = SRL::VDP1::GetAvailableMemory();
        const size_t vdp1HeapTotal = vdp1HeapUsed + vdp1HeapFree;
        const uint16_t vdp1TexCount = SRL::VDP1::GetTextureCount();
        const uint32_t vdp1HeapPct = (vdp1HeapTotal > 0) ? static_cast<uint32_t>((vdp1HeapUsed * 100u) / vdp1HeapTotal) : 0;
        if (!heapPctFilterInit_)
        {
            heapPctFiltered_ = vdp1HeapPct;
            heapPctFilterInit_ = true;
        }
        else
        {
            // Smooth heap usage display so HP% remains stable during camera/clip changes.
            heapPctFiltered_ = static_cast<uint32_t>((heapPctFiltered_ * 7u + vdp1HeapPct) / 8u);
        }
        constexpr uint32_t kVdp1FaceCostBytes = 64;
        constexpr uint32_t kVdp1FrameBudgetBytes = 512u * 1024u;
        const uint32_t submittedFacesNow = submittedTrackFaces + submittedCarFaces;
        const uint32_t vdp1UsedNow = submittedFacesNow * kVdp1FaceCostBytes;
        const uint32_t vdp1ClampedNow = (vdp1UsedNow > kVdp1FrameBudgetBytes) ? kVdp1FrameBudgetBytes : vdp1UsedNow;
        const uint32_t vdp1PctNow = (kVdp1FrameBudgetBytes > 0) ? static_cast<uint32_t>((vdp1ClampedNow * 100u) / kVdp1FrameBudgetBytes) : 0;
        accumSubmittedFaces_ += submittedFacesNow;
        accumSamples_ += 1;
        if (vdp1ClampedNow > peakVdp1Used_) peakVdp1Used_ = vdp1ClampedNow;

        // Always show a compact VDP1 usage line every frame on multiple debug layers.
        SRL::Debug::Print(0, 23, "VDP1 FR%%:%u HP%%:%u T:%u F:%u", (unsigned)vdp1PctNow, (unsigned)heapPctFiltered_, (unsigned)vdp1TexCount, (unsigned)submittedFacesNow);
        SRL::Debug::Print(1, 1,  "VDP1 FR%%:%u HP%%:%u T:%u F:%u", (unsigned)vdp1PctNow, (unsigned)heapPctFiltered_, (unsigned)vdp1TexCount, (unsigned)submittedFacesNow);

        if ((frameCounter & 63) != 0) return;

        const uint32_t avgFaces = (accumSamples_ > 0) ? static_cast<uint32_t>(accumSubmittedFaces_ / accumSamples_) : 0;
        const uint32_t avgUsed = avgFaces * kVdp1FaceCostBytes;
        const uint32_t vdp1Used = (avgUsed > kVdp1FrameBudgetBytes) ? kVdp1FrameBudgetBytes : avgUsed;
        const uint32_t vdp1Free = (kVdp1FrameBudgetBytes > vdp1Used) ? (kVdp1FrameBudgetBytes - vdp1Used) : 0;
        const uint32_t vdp1Pct = (kVdp1FrameBudgetBytes > 0) ? static_cast<uint32_t>((vdp1Used * 100u) / kVdp1FrameBudgetBytes) : 0;
        const uint32_t peakPct = (kVdp1FrameBudgetBytes > 0) ? static_cast<uint32_t>((peakVdp1Used_ * 100u) / kVdp1FrameBudgetBytes) : 0;
        const int32_t cartPct10 = (cartTotal > 0) ? (cartUsed * 1000 / cartTotal) : 0;

        if (logCar)
        {
            SRL::Debug::Print(0, 24, "Car faces:%u verts:%u", (unsigned)faceCount, (unsigned)vertexCount);
        }
        if (logTrack) SRL::Debug::Print(0, 25, "Cart used:%d free:%d", cartUsed, cartFree);
        if (logTrack) SRL::Debug::Print(0, 26, "Cart pct:%d.%d%%", cartPct10 / 10, cartPct10 % 10);
        if (logTrack)
        {
            SRL::Debug::Print(0, 27, "VDP1 faces N:%u A:%u", (unsigned)submittedFacesNow, (unsigned)avgFaces);
            SRL::Debug::Print(0, 28, "VDP1 use A:%u P:%u", (unsigned)vdp1Used, (unsigned)peakVdp1Used_);
            SRL::Debug::Print(0, 29, "VDP1 %% A:%u P:%u", (unsigned)vdp1Pct, (unsigned)peakPct);
        }
        SRL::Debug::Print(0, 30, "VDP1 tx:%u free:%u", (unsigned)vdp1TexCount, (unsigned)vdp1Free);

        accumSubmittedFaces_ = 0;
        accumSamples_ = 0;
        peakVdp1Used_ = 0;
    }

#ifndef VDP1_POLY10_TELEMETRY
#define VDP1_POLY10_TELEMETRY 1
#endif
    void PresentPolygonTelemetry(uint32_t vblankCounter, uint32_t trackFaces,
                                 uint32_t carFaces)
    {
#if VDP1_POLY10_TELEMETRY
        PresentPolygonBudgetOverlay(vblankCounter, trackFaces, carFaces);
#else
        (void)vblankCounter; (void)trackFaces; (void)carFaces;
#endif
    }

private:
    SpeedometerSystem* speedometer_ = nullptr;
    MinimapSystem* minimap_ = nullptr;
    // SGL_MAX_POLYGONS is the per-frame SGL work-area limit. Track
    // initialization reserves 64 for non-track content, so this reports the
    // shared ceiling and the peak headroom for additional visible 3D objects.
    static constexpr uint32_t kPolygonBudget = static_cast<uint32_t>(SGL_MAX_POLYGONS);
#ifdef SRL_MODE_NTSC
    static constexpr uint32_t kDisplayRefreshHz = 60u;
#else
    static constexpr uint32_t kDisplayRefreshHz = 50u;
#endif
    static constexpr uint32_t kPolygonSampleVblanks = kDisplayRefreshHz * 10u;

    void PresentPolygonBudgetOverlay(uint32_t vblankCounter,
                                     uint32_t submittedTrackFaces,
                                     uint32_t submittedCarFaces)
    {
        if (!polygonSampleVblankValid_)
        {
            polygonSampleStartVblank_ = vblankCounter;
            polygonInstantStartVblank_ = vblankCounter;
            polygonSampleVblankValid_ = true;
            // Row 24 belongs to the camera controls and is rewritten every frame.
            SRL::Debug::Print(0, 9, "POLY10 aguardando 10 segundos       ");
        }

        const uint32_t submittedFacesNow = submittedTrackFaces + submittedCarFaces;
        if ((vblankCounter - polygonInstantStartVblank_) >= kDisplayRefreshHz)
        {
            SRL::Debug::Print(0, 8, "POLY1 F:%u T:%u C:%u             ",
                              static_cast<unsigned>(submittedFacesNow),
                              static_cast<unsigned>(submittedTrackFaces),
                              static_cast<unsigned>(submittedCarFaces));
            polygonInstantStartVblank_ = vblankCounter;
        }
        polygonTrackFacesAccum_ += submittedTrackFaces;
        polygonCarFacesAccum_ += submittedCarFaces;
        ++polygonSampleFrames_;
        if (submittedFacesNow > polygonPeakFaces_)
        {
            polygonPeakFaces_ = submittedFacesNow;
        }

        if ((vblankCounter - polygonSampleStartVblank_) < kPolygonSampleVblanks)
        {
            return;
        }

        const uint32_t sampleFrames = (polygonSampleFrames_ > 0u)
            ? polygonSampleFrames_
            : 1u;
        const uint32_t averageTrackFaces = polygonTrackFacesAccum_ / sampleFrames;
        const uint32_t averageCarFaces = polygonCarFacesAccum_ / sampleFrames;
        const uint32_t averageFaces = (polygonTrackFacesAccum_ + polygonCarFacesAccum_) / sampleFrames;
        const int32_t peakMargin = static_cast<int32_t>(kPolygonBudget) -
                                   static_cast<int32_t>(polygonPeakFaces_);

        // Updated by elapsed VBlank time, independently of memory telemetry.
        SRL::Debug::Print(0, 9, "POLY10 A:%u P:%u M:%d T:%u C:%u   ",
                          static_cast<unsigned>(averageFaces),
                          static_cast<unsigned>(polygonPeakFaces_),
                          static_cast<int>(peakMargin),
                          static_cast<unsigned>(averageTrackFaces),
                          static_cast<unsigned>(averageCarFaces));
#ifndef PHYS_ENABLE_MEM10_OVERLAY
#define PHYS_ENABLE_MEM10_OVERLAY 1
#endif
#if PHYS_ENABLE_MEM10_OVERLAY
        PresentMemoryBudgetOverlay();
#endif

        polygonSampleStartVblank_ = vblankCounter;
        polygonTrackFacesAccum_ = 0u;
        polygonCarFacesAccum_ = 0u;
        polygonSampleFrames_ = 0u;
        polygonPeakFaces_ = 0u;
    }

    // Values are free KiB. VDP1 excludes its preceding command-table
    // reservation; VDP2 sums the four physical banks used by this project.
    static void PresentMemoryBudgetOverlay()
    {
        const auto highWorkRam = SRL::Memory::HighWorkRam::GetReport();
        const auto lowWorkRam = SRL::Memory::LowWorkRam::GetReport();
        const auto cartRam = SRL::Memory::CartRam::GetReport();

        const size_t highFree = highWorkRam.FreeSize;
        const size_t lowFree = lowWorkRam.FreeSize;

        constexpr size_t kVdp1TextureCapacity =
            static_cast<size_t>(SRL::VDP1::UserAreaEnd - (SpriteVRAM + CGADDRESS));
        const size_t vdp1ReportedFree = SRL::VDP1::GetAvailableMemory();
        const size_t vdp1Free = (SRL::VDP1::GetTextureCount() == 0u)
            ? kVdp1TextureCapacity
            : ((vdp1ReportedFree <= kVdp1TextureCapacity)
                ? vdp1ReportedFree
                : kVdp1TextureCapacity);
        const size_t vdp2Free =
            SRL::VDP2::VRAM::GetAvailable(SRL::VDP2::VramBank::A0) +
            SRL::VDP2::VRAM::GetAvailable(SRL::VDP2::VramBank::A1) +
            SRL::VDP2::VRAM::GetAvailable(SRL::VDP2::VramBank::B0) +
            SRL::VDP2::VRAM::GetAvailable(SRL::VDP2::VramBank::B1);
        // Rows 13-14 are not used by the track or frame-timing overlays.
        // Values are free KiB; largest blocks help distinguish exhaustion from
        // allocator fragmentation. This sampler runs only once per 10 seconds.
        SRL::Debug::Print(0, 13, "MEM10 H:%u L:%u C:%u V1:%u V2:%u          ",
                          static_cast<unsigned>(highFree / 1024u),
                          static_cast<unsigned>(lowFree / 1024u),
                          static_cast<unsigned>(cartRam.FreeSize / 1024u),
                          static_cast<unsigned>(vdp1Free / 1024u),
                          static_cast<unsigned>(vdp2Free / 1024u));
        SRL::Debug::Print(0, 14, "BLK10 H:%u L:%u               ",
                          static_cast<unsigned>(SRL::Memory::HighWorkRam::GetLargestFreeBlockSize() / 1024u),
                          static_cast<unsigned>(SRL::Memory::LowWorkRam::GetLargestFreeBlockSize() / 1024u));
    }

    HudStats stats_{};
    uint64_t accumSubmittedFaces_ = 0;
    uint32_t accumSamples_ = 0;
    uint32_t peakVdp1Used_ = 0;
    uint32_t heapPctFiltered_ = 0;
    bool heapPctFilterInit_ = false;
    uint32_t polygonSampleStartVblank_ = 0u;
    uint32_t polygonInstantStartVblank_ = 0u;
    uint32_t polygonTrackFacesAccum_ = 0u;
    uint32_t polygonCarFacesAccum_ = 0u;
    uint32_t polygonSampleFrames_ = 0u;
    uint32_t polygonPeakFaces_ = 0u;
    bool polygonSampleVblankValid_ = false;
};
