#include <algorithm>
#include <srl.hpp>

#include "modelObject.hpp"

#include "camera_system.hpp"

#include "car_system.hpp"
#include "render_pipeline.hpp"
#include "runtime_null_systems.hpp"
#include "car_audio_system.hpp"
#include "cd_asset_bootstrap_runtime_bridge.hpp"
#include "cd_asset_transition_ops.hpp"
#include "game_loop_cd_asset_decision_bridge_assembler.hpp"
#include "memory_budget_runtime_bridge.hpp"
#include "project_voice_router.hpp"
#include "simple_car_physics.hpp"
#include "simple_gameplay_tick.hpp"
#include "track_collision_query.hpp"

#include "hud_system.hpp"

#include "application_state.hpp"
#include "background_manager.hpp"
#include "game_loop_system.hpp"
#include "game_menu_screen.hpp"
#include "track_system.hpp"

#include <array>
#include <memory>
#include <cstddef>
#include <vector>
#include <cstdio>


#include "resource_loader.hpp"

using namespace SRL::Types;

using namespace SRL::Math::Types;

// Perfil de benchmark:
// - telemetria pesada desligada
// - overlay minimo de FPS (cadence ~1 Hz inside UpdateRealtimeFpsOverlay)
constexpr bool kEnableBenchmarkProfile = true;
constexpr bool kEnableRuntimeStatsLogs = !kEnableBenchmarkProfile;
constexpr bool kEnableMinimalFpsOverlay = true;
// Fase 1 FPS A/B: sticky POC MLOG rows also tax NBG3 — keep off under benchmark.
constexpr bool kLog = !kEnableBenchmarkProfile;
constexpr bool kCarLogs = false;
constexpr bool kVerboseFrameLogs = false;
#ifndef PHYSICS_POC_MODE
#define PHYSICS_POC_MODE 0
#endif
#ifndef SPEEDOMETER_HUD
#define SPEEDOMETER_HUD 1
#endif
#ifndef MINIMAP_HUD
#define MINIMAP_HUD 1
#endif
#ifndef GAME_MENU_ENABLED
#define GAME_MENU_ENABLED 1
#endif
#ifndef TIME_ATTACK_LAPS
#define TIME_ATTACK_LAPS 3
#endif
static_assert(TIME_ATTACK_LAPS >= 1 && TIME_ATTACK_LAPS <= TimeAttack::kMaxLaps,
              "TIME_ATTACK_LAPS must be in 1..12");
static uint32_t g_timeAttackRecordCourseTicks = 0u; // RAM only; no backup write yet.
constexpr bool kPhysicsPocMode = (PHYSICS_POC_MODE != 0);
constexpr bool kEnableSpeedometerHud = (SPEEDOMETER_HUD != 0);
constexpr bool kEnableMinimapHud = (MINIMAP_HUD != 0);
#define MLOG(...) do { if constexpr (kLog) { SRL::Debug::Print(__VA_ARGS__); } } while(0)

// Car smooth-face GRDA base in VDP1 gouraud VRAM (ATTR.Gouraud = 0xe000 + offset).
// Must stay above any track dynamic-light face count written into the shared pool.
static constexpr size_t kCarGouraudOffset = 4096;
static constexpr int32_t kFallbackSpawnX = 5177;
static constexpr int32_t kFallbackSpawnY = 208;
static constexpr int32_t kFallbackSpawnZ = 1054;
volatile uint32_t g_srlAppVblankCounter = 0;

using CarAnchorPoints = Game::CdAssetSystem::CarAnchorPoints;

// Align the initial car position with the logical head of the render window.
// The catalog center supplies X/Z; Y is projected onto asphalt so the bounds
// center of tall scenery cannot leave the car above or below the road.
static bool ResolveInitialCarSpawn(const TrackSystem& trackSystem,
                                   bool trackSystemReady,
                                   const Vector3D& trackOffset,
                                   Vector3D& ioCarWorldPosition,
                                   int32_t* outSegmentId = nullptr)
{
    if (outSegmentId) *outSegmentId = -1;
    if (!trackSystemReady || !trackSystem.Ready()) return false;

    int32_t firstRenderedSegmentId = -1;
    if (!trackSystem.GetRenderWindowSegmentIdAt(0u, firstRenderedSegmentId) ||
        firstRenderedSegmentId <= 0)
    {
        return false;
    }

    Vector3D segmentCenter{};
    if (!trackSystem.FindSegmentCenterById(firstRenderedSegmentId,
                                           trackOffset,
                                           segmentCenter))
    {
        return false;
    }

    static constexpr uint8_t kAsphaltSurfaceType = 1u;
    Fxp surfaceY = segmentCenter.Y;
    int32_t surfaceSegmentId = -1;
    if (trackSystem.FindSurfaceYBySurfaceTypeSet(segmentCenter,
                                                 trackOffset,
                                                 &kAsphaltSurfaceType,
                                                 1u,
                                                 surfaceY,
                                                 &surfaceSegmentId,
                                                 firstRenderedSegmentId,
                                                 false) &&
        surfaceSegmentId == firstRenderedSegmentId)
    {
        segmentCenter.Y = surfaceY;
    }

    ioCarWorldPosition = segmentCenter;
    if (outSegmentId) *outSegmentId = firstRenderedSegmentId;
    return true;
}

extern "C" uint32_t SRL_AppGetVblankCounter()
{
    return g_srlAppVblankCounter;
}

// VBlank handler without Event dispatch to avoid invalid callback jumps in OnVblank.
static void SafeVblankNoEvent()
{
    slGetStatus();
    SRL::Input::Management::RefreshPeripherals();
    SRL::Input::Gun::VblankRefresh();
    g_srlAppVblankCounter = g_srlAppVblankCounter + 1u;
}

static int32_t NormalizeYawDeg360Main(int32_t yawDeg)
{
    yawDeg %= 360;
    if (yawDeg < 0) yawDeg += 360;
    return yawDeg;
}

static int32_t NormalizeSignedYawDegMain(int32_t yawDeg)
{
    yawDeg = NormalizeYawDeg360Main(yawDeg);
    if (yawDeg > 180) yawDeg -= 360;
    return yawDeg;
}

static bool ComputeGameplayYawFromModelForwardRaw(int32_t forwardXRaw,
                                                  int32_t forwardZRaw,
                                                  int32_t& outYawDeg)
{
    if (forwardXRaw == 0 && forwardZRaw == 0) return false;

    // MeshRenderer applies X180 + Z180 before yaw, equivalent to Y180 for direction vectors.
    const int32_t rdxRaw = -forwardXRaw;
    const int32_t rdzRaw = -forwardZRaw;
    const auto angle = SRL::Math::Trigonometry::Atan2(
        SRL::Math::Types::Fxp::BuildRaw(rdxRaw),
        SRL::Math::Types::Fxp::BuildRaw(-rdzRaw));
    const auto yawDegFxp = angle.ToDegrees();
    outYawDeg = NormalizeYawDeg360Main((yawDegFxp.RawValue() + (1 << 15)) >> 16);
    return true;
}

static bool ComputeCarVisualYawOffsetFromAnchors(const CarAnchorPoints& anchors, int32_t& outOffsetDeg)
{
    if (!anchors.valid) return false;
    const int32_t dxRaw = (anchors.front.X - anchors.rear.X).RawValue();
    const int32_t dzRaw = (anchors.front.Z - anchors.rear.Z).RawValue();
    int32_t modelForwardYawDeg = 0;
    if (!ComputeGameplayYawFromModelForwardRaw(dxRaw, dzRaw, modelForwardYawDeg)) return false;
    outOffsetDeg = NormalizeSignedYawDegMain(-modelForwardYawDeg);
    return true;
}

static Vector3D ComputeCarModelCenter(ModelObject* carPtr, uint32_t meshCount, bool isSmoothMesh);
static bool ComputeCarVisualYawOffsetFromFrontMarkerMesh(ModelObject* carPtr,
                                                         uint32_t meshCount,
                                                         bool isSmoothMesh,
                                                         const Vector3D& modelCenter,
                                                         size_t meshIndex,
                                                         int32_t& outVisualYawOffsetDeg,
                                                         int32_t& outYawDeg,
                                                         uint32_t& outVertexCount,
                                                         uint32_t& outFaceCount);

struct SbaShadowBootstrapRuntimeState
{
    GameLoopRuntime::CdAssetSbaBootstrapDecisionPacket decision{};
    std::unique_ptr<ModelObject> model{};
    std::unique_ptr<MeshRenderer> renderer{};
    bool loaded = false;
    uint16_t meshCount = 0;
    uint16_t faceCount = 0;
};

static SbaShadowBootstrapRuntimeState LoadSbaShadowBootstrapAssetsIfEnabled(bool renderCar)
{
    SbaShadowBootstrapRuntimeState state{};
    constexpr bool kEnableSbaShadowModelLoad = true;
    if (!renderCar || !kEnableSbaShadowModelLoad)
    {
        return state;
    }

    state.decision = Game::CdAssetBootstrapRuntimeBridge::BuildSbaShadowModelDecision();
    if (!state.decision.shouldAttemptSbaModelLoad || state.decision.resolvedSbaPath == nullptr)
    {
        return state;
    }

    state.model = std::make_unique<ModelObject>(
        state.decision.resolvedSbaPath,
        0,
        false,
        0,
        false,
        false,
        false);
    if (!state.model || state.model->GetMeshCount() == 0 || state.model->GetFaceCount() == 0)
    {
        return state;
    }

    state.model->ForceSolidColorPreserveDisplay(SRL::Types::HighColor::FromRGB555(0, 0, 0));
    state.model->ForceHalfTransparency(true);

    MeshRenderer::Config sbaCfg{};
    sbaCfg.modelCenter = ComputeCarModelCenter(state.model.get(),
                                               state.model->GetMeshCount(),
                                               state.model->IsSmooth());
    sbaCfg.lightDirection = Vector3D(0.35, -0.15, 0.35);
    sbaCfg.drawOrderCount = std::min<size_t>(8u, state.model->GetMeshCount());
    for (size_t i = 0; i < sbaCfg.drawOrderCount; ++i)
    {
        sbaCfg.drawOrder[i] = i;
    }
    sbaCfg.useBudget = false;
    sbaCfg.rotateModelX180 = false;
    sbaCfg.rotateModelZ180 = false;
    state.renderer = std::make_unique<MeshRenderer>(*state.model,
                                                    state.model->IsSmooth(),
                                                    sbaCfg);
    state.loaded = (state.renderer != nullptr);
    state.meshCount = static_cast<uint16_t>(state.model->GetMeshCount());
    state.faceCount = static_cast<uint16_t>(state.model->GetFaceCount());
    return state;
}

struct CarAnchorBootstrapFallback
{
    int32_t visualYawOffsetDeg = 0;
    int32_t gameplayYawDeg = 0;
    bool hasVisualYawOffset = false;
    bool hasGameplayYaw = false;
};

struct CarAnchorBootstrapFallbackResult
{
    GameLoopRuntime::CdAssetBootstrapDecisionBridgePacket bridge{};
    CarAnchorBootstrapFallback fallback{};
};

struct CarBootstrapVisualYawSelection
{
    int32_t visualYawOffsetDeg = 0;
    int32_t debugYawDeg = 0;
    bool usedMarkerOffset = false;
    bool usedAnchorOffset = false;
};

struct CarBootstrapVisualYawSetup
{
    int32_t visualYawOffsetDeg = 0;
    int32_t debugYawDeg = 0;
    uint32_t markerVerts = 0;
    uint32_t markerFaces = 0;
    bool usedMarkerOffset = false;
    bool usedAnchorOffset = false;
};

struct BootstrapCarRuntimeState
{
    std::unique_ptr<Game::CarSystem> carSystem{};
    CarBootstrapVisualYawSetup visualYawSetup{};
};

static CarAnchorBootstrapFallback BuildCarAnchorBootstrapFallback(
    const GameLoopRuntime::CdAssetAnchorBootstrapDecisionPacket& decision)
{
    CarAnchorBootstrapFallback fallback{};
    if (!decision.shouldUseAnchorFallback)
    {
        return fallback;
    }

    fallback.hasVisualYawOffset =
        ComputeCarVisualYawOffsetFromAnchors(decision.anchors, fallback.visualYawOffsetDeg);
    if (!decision.hasValidAnchors)
    {
        return fallback;
    }

    const int32_t dxRaw = (decision.anchors.front.X - decision.anchors.rear.X).RawValue();
    const int32_t dzRaw = (decision.anchors.front.Z - decision.anchors.rear.Z).RawValue();
    fallback.hasGameplayYaw =
        ComputeGameplayYawFromModelForwardRaw(dxRaw, dzRaw, fallback.gameplayYawDeg);
    return fallback;
}

static CarAnchorBootstrapFallbackResult ResolveCarAnchorBootstrapFallback(
    const GameLoopRuntime::CdAssetSbaBootstrapDecisionPacket& sbaDecision)
{
    CarAnchorBootstrapFallbackResult result{};
    result.bridge = Game::CdAssetBootstrapRuntimeBridge::BuildSbaAnchorDecisionBridge(
        sbaDecision);
    result.fallback = BuildCarAnchorBootstrapFallback(result.bridge.anchor);
    return result;
}

static CarBootstrapVisualYawSelection ResolveCarBootstrapVisualYawSelection(
    int32_t markerVisualYawOffsetDeg,
    bool markerOffsetValid,
    int32_t markerYawDeg,
    const CarAnchorBootstrapFallback& anchorFallback)
{
    CarBootstrapVisualYawSelection selection{};
    selection.visualYawOffsetDeg = markerVisualYawOffsetDeg;
    selection.debugYawDeg = markerYawDeg;
    selection.usedMarkerOffset = markerOffsetValid;
    if (markerOffsetValid)
    {
        return selection;
    }

    if (!anchorFallback.hasVisualYawOffset)
    {
        return selection;
    }

    selection.visualYawOffsetDeg = anchorFallback.visualYawOffsetDeg;
    selection.usedAnchorOffset = true;
    if (anchorFallback.hasGameplayYaw)
    {
        selection.debugYawDeg = anchorFallback.gameplayYawDeg;
    }
    return selection;
}

static CarBootstrapVisualYawSetup ResolveCarBootstrapVisualYawSetup(
    ModelObject* carPtr,
    uint32_t meshCount,
    bool isSmoothMesh,
    const Vector3D& modelCenter,
    const GameLoopRuntime::CdAssetSbaBootstrapDecisionPacket& sbaDecision)
{
    CarBootstrapVisualYawSetup setup{};
    int32_t markerVisualYawOffsetDeg = 0;
    constexpr size_t kFrontMarkerMeshIndex = 5u;
    int32_t markerYawDeg = 0;
    const bool markerOffsetValid = ComputeCarVisualYawOffsetFromFrontMarkerMesh(
        carPtr,
        meshCount,
        isSmoothMesh,
        modelCenter,
        kFrontMarkerMeshIndex,
        markerVisualYawOffsetDeg,
        markerYawDeg,
        setup.markerVerts,
        setup.markerFaces);

    const auto anchorBootstrap = ResolveCarAnchorBootstrapFallback(sbaDecision);
    const auto yawSelection = ResolveCarBootstrapVisualYawSelection(markerVisualYawOffsetDeg,
                                                                    markerOffsetValid,
                                                                    markerYawDeg,
                                                                    anchorBootstrap.fallback);
    setup.visualYawOffsetDeg = yawSelection.visualYawOffsetDeg;
    setup.debugYawDeg = yawSelection.debugYawDeg;
    setup.usedMarkerOffset = yawSelection.usedMarkerOffset;
    setup.usedAnchorOffset = yawSelection.usedAnchorOffset;
    return setup;
}

static const char* DescribeCarBootstrapVisualYawSource(const CarBootstrapVisualYawSetup& setup)
{
    return setup.usedMarkerOffset ? "M6" : (setup.usedAnchorOffset ? "JS" : "DF");
}

static bool ComputeCarMeshCenterByIndex(ModelObject* carPtr,
                                        uint32_t meshCount,
                                        bool isSmoothMesh,
                                        size_t meshIndex,
                                        Vector3D& outCenter,
                                        uint32_t* outVertexCount = nullptr,
                                        uint32_t* outFaceCount = nullptr)
{
    outCenter = Vector3D(0.0, 0.0, 0.0);
    if (!carPtr || meshIndex >= static_cast<size_t>(meshCount)) return false;

    if (isSmoothMesh)
    {
        auto* mesh = carPtr->GetMesh<SRL::Types::SmoothMesh>(meshIndex);
        if (!mesh || mesh->VertexCount == 0) return false;
        if (outVertexCount) *outVertexCount = static_cast<uint32_t>(mesh->VertexCount);
        if (outFaceCount) *outFaceCount = static_cast<uint32_t>(mesh->FaceCount);
        int64_t sumX = 0;
        int64_t sumY = 0;
        int64_t sumZ = 0;
        for (size_t v = 0; v < mesh->VertexCount; ++v)
        {
            sumX += static_cast<int64_t>(mesh->Vertices[v].X.RawValue());
            sumY += static_cast<int64_t>(mesh->Vertices[v].Y.RawValue());
            sumZ += static_cast<int64_t>(mesh->Vertices[v].Z.RawValue());
        }
        const int64_t count = static_cast<int64_t>(mesh->VertexCount);
        outCenter = Vector3D(
            Fxp::BuildRaw(static_cast<int32_t>(sumX / count)),
            Fxp::BuildRaw(static_cast<int32_t>(sumY / count)),
            Fxp::BuildRaw(static_cast<int32_t>(sumZ / count)));
        return true;
    }

    auto* mesh = carPtr->GetMesh<SRL::Types::Mesh>(meshIndex);
    if (!mesh || mesh->VertexCount == 0) return false;
    if (outVertexCount) *outVertexCount = static_cast<uint32_t>(mesh->VertexCount);
    if (outFaceCount) *outFaceCount = static_cast<uint32_t>(mesh->FaceCount);
    int64_t sumX = 0;
    int64_t sumY = 0;
    int64_t sumZ = 0;
    for (size_t v = 0; v < mesh->VertexCount; ++v)
    {
        sumX += static_cast<int64_t>(mesh->Vertices[v].X.RawValue());
        sumY += static_cast<int64_t>(mesh->Vertices[v].Y.RawValue());
        sumZ += static_cast<int64_t>(mesh->Vertices[v].Z.RawValue());
    }
    const int64_t count = static_cast<int64_t>(mesh->VertexCount);
    outCenter = Vector3D(
        Fxp::BuildRaw(static_cast<int32_t>(sumX / count)),
        Fxp::BuildRaw(static_cast<int32_t>(sumY / count)),
        Fxp::BuildRaw(static_cast<int32_t>(sumZ / count)));
    return true;
}

static bool ComputeCarVisualYawOffsetFromFrontMarkerMesh(ModelObject* carPtr,
                                                         uint32_t meshCount,
                                                         bool isSmoothMesh,
                                                         const Vector3D& modelCenter,
                                                         size_t markerMeshIndex,
                                                         int32_t& outOffsetDeg,
                                                         int32_t& outMarkerYawDeg,
                                                         uint32_t& outMarkerVertexCount,
                                                         uint32_t& outMarkerFaceCount)
{
    Vector3D markerCenter{};
    outMarkerVertexCount = 0;
    outMarkerFaceCount = 0;
    if (!ComputeCarMeshCenterByIndex(carPtr,
                                     meshCount,
                                     isSmoothMesh,
                                     markerMeshIndex,
                                     markerCenter,
                                     &outMarkerVertexCount,
                                     &outMarkerFaceCount))
    {
        return false;
    }

    const int32_t dxRaw = (markerCenter.X - modelCenter.X).RawValue();
    const int32_t dzRaw = (markerCenter.Z - modelCenter.Z).RawValue();
    const int32_t absDx = (dxRaw < 0) ? -dxRaw : dxRaw;
    const int32_t absDz = (dzRaw < 0) ? -dzRaw : dzRaw;
    if ((absDx + absDz) < (1 << 8))
    {
        return false;
    }

    if (!ComputeGameplayYawFromModelForwardRaw(dxRaw, dzRaw, outMarkerYawDeg))
    {
        return false;
    }
    outOffsetDeg = NormalizeSignedYawDegMain(-outMarkerYawDeg);
    return true;
}

// Simple shading table

HighColor shadingTable[32] = {

    HighColor::FromRGB555(0, 0, 0), HighColor::FromRGB555(1, 1, 1),

    HighColor::FromRGB555(2, 2, 2), HighColor::FromRGB555(3, 3, 3),

    HighColor::FromRGB555(4, 4, 4), HighColor::FromRGB555(5, 5, 5),

    HighColor::FromRGB555(6, 6, 6), HighColor::FromRGB555(7, 7, 7),

    HighColor::FromRGB555(8, 8, 8), HighColor::FromRGB555(9, 9, 9),

    HighColor::FromRGB555(10, 10, 10), HighColor::FromRGB555(11, 11, 11),

    HighColor::FromRGB555(12, 12, 12), HighColor::FromRGB555(13, 13, 13),

    HighColor::FromRGB555(14, 14, 14), HighColor::FromRGB555(15, 15, 15),

    HighColor::FromRGB555(16, 16, 16), HighColor::FromRGB555(17, 17, 17),

    HighColor::FromRGB555(18, 18, 18), HighColor::FromRGB555(19, 19, 19),

    HighColor::FromRGB555(20, 20, 20), HighColor::FromRGB555(21, 21, 21),

    HighColor::FromRGB555(22, 22, 22), HighColor::FromRGB555(23, 23, 23),

    HighColor::FromRGB555(24, 24, 24), HighColor::FromRGB555(25, 25, 25),

    HighColor::FromRGB555(26, 26, 26), HighColor::FromRGB555(27, 27, 27),

    HighColor::FromRGB555(28, 28, 28), HighColor::FromRGB555(29, 29, 29),

    HighColor::FromRGB555(30, 30, 30), HighColor::FromRGB555(31, 31, 31)

};

// Representa o pipeline de carga do carro: cart (DRAM 4MB) e c??????pia opcional na WRAM.
struct CarPipeline
{
    CarLoadResult cart;                     // Resultado da carga obrigat??????ria no cart.
    std::unique_ptr<ModelObject> wramCopy;  // C??????pia independente na work RAM.

    // Retorna o modelo ativo (c??????pia em WRAM se existir, sen?????o o do cart).
    ModelObject* ActiveModel() const { return wramCopy ? wramCopy.get() : cart.car.get(); }

    // Indica se h????? um modelo utiliz?????vel.
    bool Loaded() const
    {
        // WRAM-first moves the car out of the temporary Cart result and clears
        // cart.loaded, so the active WRAM model is also a valid loaded state.
        return ActiveModel() != nullptr && (wramCopy != nullptr || cart.loaded);
    }
};

// Models and renderers live for the whole race. ModelObject uploads its
// embedded textures at load time; the track texture heap must start afterward.
struct CarLodAssets
{
    std::unique_ptr<ModelObject> model2, model3;
    std::unique_ptr<MeshRenderer> renderer2, renderer3;

    static void Load(const char* const* paths, size_t count,
                     std::unique_ptr<ModelObject>& model,
                     std::unique_ptr<MeshRenderer>& renderer,
                     const Vector3D& light)
    {
        SRL::Cd::ChangeDir((const char*)0);
        const char* path = CdAssetDomain::ResolveExistingPath(paths, count);
        if (!path) return;
        const uint16_t textureStart = SRL::VDP1::GetTextureCount();
        model = std::make_unique<ModelObject>(path, kCarGouraudOffset, false, 0, false, true, false);
        if (!model || !model->GetMeshCount() || !model->GetFaceCount() ||
            (model->GetTextureCount() > 0 &&
             static_cast<size_t>(SRL::VDP1::GetTextureCount() - textureStart) < model->GetTextureCount()))
        {
            model.reset();
            SRL::VDP1::ResetTextureHeap(textureStart);
            return;
        }
        model->ForceSortMode(SRL::Types::Attribute::SortMode::Minimum);
        model->ForceUnlitKeepTextures();
        MeshRenderer::Config config{};
        config.modelCenter = ComputeCarModelCenter(model.get(), static_cast<uint32_t>(model->GetMeshCount()), model->IsSmooth());
        config.lightDirection = light;
        config.rotateModelX180 = true;
        config.rotateModelZ180 = true;
        renderer = std::make_unique<MeshRenderer>(*model, model->IsSmooth(), config);
    }
    void Initialize(const Vector3D& light)
    {
        static constexpr const char* lod2[] = {"CD/DATA/F1LOD2.NYA;1", "DATA/F1LOD2.NYA;1", "F1LOD2.NYA;1", "F1LOD2.NYA"};
        static constexpr const char* lod3[] = {"CD/DATA/F1LOD3.NYA;1", "DATA/F1LOD3.NYA;1", "F1LOD3.NYA;1", "F1LOD3.NYA"};
        Load(lod2, sizeof(lod2)/sizeof(lod2[0]), model2, renderer2, light);
        Load(lod3, sizeof(lod3)/sizeof(lod3[0]), model3, renderer3, light);
    }
};

// Executa a carga CD -> cart (4MB) e opcionalmente cart -> WRAM.
static CarPipeline LoadCarPipeline(const char* const* paths, size_t pathCount, bool makeWramCopy, size_t gouraudOffset)
{
    CarPipeline pipe{};
    const char* chosenPath = CdAssetDomain::ResolveExistingPath(paths, pathCount);

    // 1) Prefer WRAM-first when requested.
    // This avoids a second full load (including textures) and prevents runtime
    // dependence on CART allocations for the live car mesh.
    if (makeWramCopy)
    {
        CarLoadResult wram = LoadCarToCart(paths, pathCount, /*forceCart*/false, gouraudOffset);
        if (wram.loaded && wram.car &&
            wram.car->GetMeshCount() > 0 && wram.car->GetFaceCount() > 0)
        {
            pipe.wramCopy = std::move(wram.car);
            pipe.cart.loaded = false;
            return pipe;
        }
        if (chosenPath)
        {
            // Fallback legado por caminho direto (caso o loader robusto falhe).
            pipe.wramCopy = std::make_unique<ModelObject>(chosenPath, gouraudOffset, false, 0, false, false, false);
            if (!pipe.wramCopy || pipe.wramCopy->GetMeshCount() == 0 || pipe.wramCopy->GetFaceCount() == 0)
            {
                // Se a copia por caminho falhar, cair para fluxo CART abaixo.
                pipe.wramCopy.reset();
            }
            else
            {
                pipe.cart.loaded = false;
                return pipe;
            }
        }
    }

    // 2) Fallback: carga principal no cart (forceCart = true garante DRAM 4MB).
    pipe.cart = LoadCarToCart(paths, pathCount, /*forceCart*/true, gouraudOffset);
    return pipe;
}

static void RefreshCarModelMetrics(ModelObject* carPtr,
                                   bool& outCarWasSmooth,
                                   bool& outIsSmoothMesh,
                                   uint32_t& outFaceCount,
                                   uint32_t& outVertexCount,
                                   uint32_t& outMeshCount)
{
    outCarWasSmooth = carPtr ? carPtr->IsSmooth() : false;
    outIsSmoothMesh = outCarWasSmooth;
    outFaceCount = carPtr ? carPtr->GetFaceCount() : 0;
    outVertexCount = carPtr ? carPtr->GetVertexCount() : 0;
    outMeshCount = carPtr ? carPtr->GetMeshCount() : 0;
}

static void ValidateCarTextureSlots(ModelObject* carPtr, uint32_t meshCount, bool isSmoothMesh);

static void SyncLoadedCarState(ModelObject* carPtr,
                               bool carValid,
                               bool logCar,
                               bool& outCarWasSmooth,
                               bool& outIsSmoothMesh,
                               uint32_t& outFaceCount,
                               uint32_t& outVertexCount,
                               uint32_t& outMeshCount)
{
    RefreshCarModelMetrics(carPtr, outCarWasSmooth, outIsSmoothMesh, outFaceCount, outVertexCount, outMeshCount);
    if (!carValid && logCar)
    {
        MLOG(0, 7, "Carro nao carregou (meshes/faces zero)");
    }
    ValidateCarTextureSlots(carPtr, outMeshCount, outIsSmoothMesh);
    // SORT_MIN: sort by foremost vertex so car tends to win coplanar asphalt seams
    // (VDP1 has no Z-buffer; Center sort was fighting road faces at segment joins).
    // Unlit textured faces + DrawAsFlat (slPutPolygon) — no UseLight/UseGouraud and
    // no slPutPolygonX, so shading cannot track track-segment visibility.
    if (carPtr && carValid)
    {
        carPtr->ForceSortMode(SRL::Types::Attribute::SortMode::Minimum);
        carPtr->ForceUnlitKeepTextures();
    }
}

static Vector3D ComputeCarModelCenter(ModelObject* carPtr, uint32_t meshCount, bool isSmoothMesh)
{
    Vector3D center(0.0, 0.0, 0.0);
    if (!carPtr || meshCount == 0) return center;

    Vector3D minCar(32767, 32767, 32767);
    Vector3D maxCar(-32768, -32768, -32768);
    for (size_t m = 0; m < meshCount; ++m)
    {
        if (isSmoothMesh)
        {
            auto* mesh = carPtr->GetMesh<SRL::Types::SmoothMesh>(m);
            if (!mesh) continue;
            for (size_t v = 0; v < mesh->VertexCount; ++v)
            {
                const auto& p = mesh->Vertices[v];
                minCar.X = SRL::Math::Min(minCar.X, p.X);
                minCar.Y = SRL::Math::Min(minCar.Y, p.Y);
                minCar.Z = SRL::Math::Min(minCar.Z, p.Z);
                maxCar.X = SRL::Math::Max(maxCar.X, p.X);
                maxCar.Y = SRL::Math::Max(maxCar.Y, p.Y);
                maxCar.Z = SRL::Math::Max(maxCar.Z, p.Z);
            }
        }
        else
        {
            auto* mesh = carPtr->GetMesh<SRL::Types::Mesh>(m);
            if (!mesh) continue;
            for (size_t v = 0; v < mesh->VertexCount; ++v)
            {
                const auto& p = mesh->Vertices[v];
                minCar.X = SRL::Math::Min(minCar.X, p.X);
                minCar.Y = SRL::Math::Min(minCar.Y, p.Y);
                minCar.Z = SRL::Math::Min(minCar.Z, p.Z);
                maxCar.X = SRL::Math::Max(maxCar.X, p.X);
                maxCar.Y = SRL::Math::Max(maxCar.Y, p.Y);
                maxCar.Z = SRL::Math::Max(maxCar.Z, p.Z);
            }
        }
    }

    center.X = (minCar.X + maxCar.X) / 2;
    center.Y = (minCar.Y + maxCar.Y) / 2;
    center.Z = (minCar.Z + maxCar.Z) / 2;
    return center;
}

static void ComputeCarModelBounds(ModelObject* carPtr,
                                  uint32_t meshCount,
                                  bool isSmoothMesh,
                                  Vector3D& outMin,
                                  Vector3D& outMax)
{
    outMin = Vector3D(32767, 32767, 32767);
    outMax = Vector3D(-32768, -32768, -32768);
    if (!carPtr || meshCount == 0) return;

    for (size_t m = 0; m < meshCount; ++m)
    {
        if (isSmoothMesh)
        {
            auto* mesh = carPtr->GetMesh<SRL::Types::SmoothMesh>(m);
            if (!mesh) continue;
            for (size_t v = 0; v < mesh->VertexCount; ++v)
            {
                const auto& p = mesh->Vertices[v];
                outMin.X = SRL::Math::Min(outMin.X, p.X);
                outMin.Y = SRL::Math::Min(outMin.Y, p.Y);
                outMin.Z = SRL::Math::Min(outMin.Z, p.Z);
                outMax.X = SRL::Math::Max(outMax.X, p.X);
                outMax.Y = SRL::Math::Max(outMax.Y, p.Y);
                outMax.Z = SRL::Math::Max(outMax.Z, p.Z);
            }
        }
        else
        {
            auto* mesh = carPtr->GetMesh<SRL::Types::Mesh>(m);
            if (!mesh) continue;
            for (size_t v = 0; v < mesh->VertexCount; ++v)
            {
                const auto& p = mesh->Vertices[v];
                outMin.X = SRL::Math::Min(outMin.X, p.X);
                outMin.Y = SRL::Math::Min(outMin.Y, p.Y);
                outMin.Z = SRL::Math::Min(outMin.Z, p.Z);
                outMax.X = SRL::Math::Max(outMax.X, p.X);
                outMax.Y = SRL::Math::Max(outMax.Y, p.Y);
                outMax.Z = SRL::Math::Max(outMax.Z, p.Z);
            }
        }
    }
}

static void ValidateCarTextureSlots(ModelObject* carPtr, uint32_t meshCount, bool isSmoothMesh)
{
    if (!carPtr) return;

    const int32_t firstTexture = carPtr->GetFirstTextureIndex();
    const size_t texCount = carPtr->GetTextureCount();
    if (firstTexture >= 0 && texCount > 0)
    {
        bool textureSlotError = false;
        for (size_t mi = 0; mi < meshCount && !textureSlotError; ++mi)
        {
            if (isSmoothMesh)
            {
                auto* mesh = carPtr->GetMesh<SRL::Types::SmoothMesh>(mi);
                if (!mesh || mesh->Attributes == nullptr) continue;
                for (size_t fi = 0; fi < mesh->FaceCount; ++fi)
                {
                    const auto& attr = mesh->Attributes[fi];
                    if (attr.Texture == No_Texture) continue;
                    if (attr.Texture < firstTexture || attr.Texture >= firstTexture + static_cast<int32_t>(texCount))
                    {
                        if constexpr (kCarLogs)
                        {
                            MLOG(1, 16, "Car texture slot inv??lido mesh:%lu face:%lu tex:%u outside [%d,%lu)",
                                 (unsigned long)mi, (unsigned long)fi, (unsigned)attr.Texture, firstTexture, (unsigned long)texCount);
                        }
                        textureSlotError = true;
                        break;
                    }
                }
            }
            else
            {
                auto* mesh = carPtr->GetMesh<SRL::Types::Mesh>(mi);
                if (!mesh || mesh->Attributes == nullptr) continue;
                for (size_t fi = 0; fi < mesh->FaceCount; ++fi)
                {
                    const auto& attr = mesh->Attributes[fi];
                    if (attr.Texture == No_Texture) continue;
                    if (attr.Texture < firstTexture || attr.Texture >= firstTexture + static_cast<int32_t>(texCount))
                    {
                        if constexpr (kCarLogs)
                        {
                            MLOG(1, 16, "Car texture slot inv??lido mesh:%lu face:%lu tex:%u outside [%d,%lu)",
                                 (unsigned long)mi, (unsigned long)fi, (unsigned)attr.Texture, firstTexture, (unsigned long)texCount);
                        }
                        textureSlotError = true;
                        break;
                    }
                }
            }
        }
        if constexpr (kCarLogs)
        {
            if (!textureSlotError)
            {
                MLOG(1, 17, "Car texture slots OK first:%d count:%lu", firstTexture, (unsigned long)texCount);
            }
        }
    }
    else
    {
        if constexpr (kCarLogs)
        {
            MLOG(1, 17, "Car texture slots indispon??veis primeiro:%d count:%lu", firstTexture, (unsigned long)texCount);
        }
    }
}

static void BuildCarDrawOrder(uint32_t meshCount, std::array<size_t, 5>& outOrder, size_t& outOrderCount)
{
    (void)meshCount;
    // No fixed order: allow MeshRenderer to iterate all meshes in the model.
    outOrder = {0, 1, 2, 3, 4};
    outOrderCount = 0u;
}

static Game::CarSystem::Config BuildCarBootstrapVisualConfig(
    uint32_t meshCount,
    const Vector3D& modelCenter,
    const Vector3D& lightDirection)
{
    std::array<size_t, 5> drawOrder{};
    size_t orderCount = 0;
    BuildCarDrawOrder(meshCount, drawOrder, orderCount);

    Game::CarSystem::Config carConfig{};
    carConfig.modelCenter = modelCenter;
    carConfig.lightDirection = lightDirection;
    carConfig.drawOrder = drawOrder;
    carConfig.orderCount = orderCount;
    carConfig.wireframeOnly = false;
    return carConfig;
}

static std::unique_ptr<Game::CarSystem> BuildBootstrapCarSystem(ModelObject* carPtr,
                                                                 bool carValid,
                                                                 bool isSmoothMesh,
                                                                 uint32_t meshCount,
                                                                 uint32_t faceCount,
                                                                 const Game::CarSystem::Config& carConfig)
{
    if (!carValid || !carPtr || meshCount == 0u || faceCount == 0u)
    {
        return {};
    }

    return std::make_unique<Game::CarSystem>(carPtr, isSmoothMesh, carConfig);
}

static void ApplyBootstrapCarVisualYaw(Game::CarSystem& carSystem,
                                       CameraSystem& cameraSystem,
                                       int32_t visualYawOffsetDeg)
{
    carSystem.SetVisualYawOffsetDegrees(visualYawOffsetDeg);
    cameraSystem.SetCarForwardYawOffsetDegrees(0);
}

static BootstrapCarRuntimeState BuildBootstrapCarRuntimeState(
    ModelObject* carPtr,
    bool carValid,
    bool isSmoothMesh,
    uint32_t meshCount,
    uint32_t faceCount,
    const Vector3D& modelCenter,
    const Vector3D& lightDirection,
    CameraSystem& cameraSystem,
    const Vector3D& carWorldPosition,
    const GameLoopRuntime::CdAssetSbaBootstrapDecisionPacket* sbaDecision = nullptr)
{
    BootstrapCarRuntimeState state{};
    const auto carConfig = BuildCarBootstrapVisualConfig(meshCount, modelCenter, lightDirection);
    state.carSystem = BuildBootstrapCarSystem(
        carPtr, carValid, isSmoothMesh, meshCount, faceCount, carConfig);
    if (!state.carSystem)
    {
        return state;
    }

    if (sbaDecision != nullptr)
    {
        state.visualYawSetup = ResolveCarBootstrapVisualYawSetup(
            carPtr,
            meshCount,
            isSmoothMesh,
            modelCenter,
            *sbaDecision);
    }

    ApplyBootstrapCarVisualYaw(*state.carSystem,
                               cameraSystem,
                               state.visualYawSetup.visualYawOffsetDeg);
    // Rigid + speed-scaled follow blend: camera keeps pace with the car (see CameraFollowBlendRaw).
    cameraSystem.SetChaseResponsePreset(CameraSystem::ChaseResponsePreset::Rigid);
    state.carSystem->SetWorldPosition(carWorldPosition);
    return state;
}

static GameLoopSystem::Context BuildGameLoopContext(bool* cartOkFlag,
                                                    bool enableBg,
                                                    bool renderTrack,
                                                    bool renderCar,
                                                    bool renderAxes,
                                                    bool trackSystemReady,
                                                    bool logTrack,
                                                    bool logCar,
                                                    bool enableRuntimeStatsLogs,
                                                    bool enableMinimalFpsOverlay,
                                                    bool enableSlaveSimulation,
                                                    bool slaveSimulationLockstep,
                                                    bool enableSlaveForCarPrepare,
                                                    bool enableManualGouraudCopy,
                                                    uint32_t faceCount,
                                                    uint32_t vertexCount,
                                                    const Vector3D& trackSegOffset,
                                                    const Vector3D& modelOffset,
                                                    const Vector3D& carWorldPosition,
                                                    const Vector3D& lightDirection,
                                                    BackgroundManager& bgManager,
                                                    CameraSystem& cameraSystem,
                                                    TrackSystem& trackSystem,
                                                    std::unique_ptr<Game::CarSystem>& carSystem,
                                                    MeshRenderer* carShadowRenderer,
                                                    bool renderCarShadowModel,
                                                    bool sbaLoaded,
                                                    uint16_t sbaMeshCount,
                                                    uint16_t sbaFaceCount,
                                                    RenderPipeline& renderPipeline,
                                                    HudSystem& hudSystem,
                                                    bool enableRuntimeSimulation,
                                                    bool autoLapEnabledOnStart,
                                                    bool allowAutoLapInputToggle,
                                                    Game::ITrackCollisionQuery* trackCollision,
                                                    Game::ICarPhysics* carPhysics,
                                                    Game::IGameplayTick* gameplayTick,
                                                    Game::IAudioEvents* audioEvents)
{
    GameLoopSystem::Context loopContext{};
    loopContext.cartOkFlag = cartOkFlag;
    loopContext.SetEnableBg(enableBg);
    loopContext.SetRenderTrack(renderTrack);
    loopContext.SetRenderCar(renderCar);
    loopContext.SetRenderAxes(renderAxes);
    loopContext.SetTrackSystemReady(trackSystemReady);
    loopContext.SetVerboseFrameLogs(kVerboseFrameLogs);
    loopContext.SetLogTrack(logTrack);
    loopContext.SetLogCar(logCar && kCarLogs);
    loopContext.SetEnableRuntimeStatsLogs(enableRuntimeStatsLogs);
    loopContext.SetEnableMinimalFpsOverlay(enableMinimalFpsOverlay);
    // Simulation and lockstep policy are independent toggles.
    loopContext.SetEnableSlaveForCarPrepare(enableRuntimeSimulation && enableSlaveForCarPrepare);
    loopContext.SetEnableSlaveForSimulation(enableRuntimeSimulation && enableSlaveSimulation);
    loopContext.SetSlaveSimulationLockstep(slaveSimulationLockstep);
    loopContext.SetEnableManualGouraudCopy(enableManualGouraudCopy);
    loopContext.SetAutoLapEnabledOnStart(autoLapEnabledOnStart);
    loopContext.SetAllowAutoLapInputToggle(allowAutoLapInputToggle);
    loopContext.faceCount = faceCount;
    loopContext.vertexCount = vertexCount;
    loopContext.trackSegOffset = trackSegOffset;
    loopContext.modelOffset = modelOffset;
    loopContext.carWorldPosition = carWorldPosition;
    loopContext.lightDirection = lightDirection;
    loopContext.lightColor = SRL::Types::HighColor::FromRGB555(31, 31, 31);
    loopContext.bgManager = &bgManager;
    loopContext.cameraSystem = &cameraSystem;
    loopContext.trackSystem = &trackSystem;
    loopContext.carSystem = &carSystem;
    loopContext.carShadowRenderer = carShadowRenderer;
    loopContext.SetRenderCarShadowModel(renderCarShadowModel);
    loopContext.SetSbaLoaded(sbaLoaded);
    loopContext.sbaMeshCount = sbaMeshCount;
    loopContext.sbaFaceCount = sbaFaceCount;
    loopContext.renderPipeline = &renderPipeline;
    loopContext.hudSystem = &hudSystem;
    loopContext.trackCollision = enableRuntimeSimulation ? trackCollision : nullptr;
    loopContext.carPhysics = enableRuntimeSimulation ? carPhysics : nullptr;
    loopContext.gameplayTick = enableRuntimeSimulation ? gameplayTick : nullptr;
    loopContext.audioEvents = enableRuntimeSimulation ? audioEvents : nullptr;
    return loopContext;
}

// Mini circuito analitico para POC de fisica:
// - sem streaming de segmentos
// - com rampas/declives para validar adesao vertical
class PocTrackCollisionQuery final : public Game::ITrackCollisionQuery
{
public:
    using Fxp = SRL::Math::Types::Fxp;

    bool Sample(const Vector3D& worldPosition, Vector3D& outSurfaceNormal, int32_t& outSegmentId) const override
    {
        const int32_t xUnits = ToIntUnits(worldPosition.X);
        const int32_t zUnits = ToIntUnits(worldPosition.Z);
        if (!IsInsideRoad(xUnits))
        {
            outSurfaceNormal = Vector3D(0.0, -1.0, 0.0);
            outSegmentId = -1;
            return false;
        }

        const int32_t wrappedZ = WrapLoopZ(zUnits);
        const int32_t yCenter = EvalSurfaceYUnits(wrappedZ);
        const int32_t yPrev = EvalSurfaceYUnits(WrapLoopZ(zUnits - 8));
        const int32_t yNext = EvalSurfaceYUnits(WrapLoopZ(zUnits + 8));
        const int32_t dy = yNext - yPrev;

        outSurfaceNormal = Vector3D(Fxp::BuildRaw(0),
                                    Fxp::BuildRaw(-(1 << 16)),
                                    Fxp::BuildRaw(dy << 12));
        outSegmentId = SegmentIdFromZ(wrappedZ);
        (void)yCenter;
        return true;
    }

    bool SampleSurfaceYByFamilyId(const Vector3D& worldPosition,
                                  uint16_t familyId,
                                  Fxp& outSurfaceY,
                                  int32_t* outSegmentId = nullptr,
                                  int32_t seedSegmentId = -1) const override
    {
        (void)familyId;
        (void)seedSegmentId;
        const int32_t xUnits = ToIntUnits(worldPosition.X);
        const int32_t zUnits = ToIntUnits(worldPosition.Z);
        if (!IsInsideRoad(xUnits))
        {
            if (outSegmentId) *outSegmentId = -1;
            outSurfaceY = Fxp::BuildRaw(0);
            return false;
        }

        const int32_t wrappedZ = WrapLoopZ(zUnits);
        const int32_t yUnits = EvalSurfaceYUnits(wrappedZ);
        outSurfaceY = ToFxp(yUnits);
        if (outSegmentId) *outSegmentId = SegmentIdFromZ(wrappedZ);
        return true;
    }

    bool SampleSurfaceContact(const Vector3D& worldPosition,
                              Game::SurfaceContact& outContact,
                              int32_t seedSegmentId = -1) const override
    {
        (void)seedSegmentId;
        outContact = Game::SurfaceContact{};
        const int32_t xUnits = ToIntUnits(worldPosition.X);
        const int32_t zUnits = ToIntUnits(worldPosition.Z);
        if (!IsInsideRoad(xUnits))
        {
            return false;
        }
        const int32_t wrappedZ = WrapLoopZ(zUnits);
        outContact.valid = true;
        outContact.segmentId = SegmentIdFromZ(wrappedZ);
        outContact.faceIndex = 0;
        outContact.familyId = 1u;
        outContact.surfaceType = 1u;
        outContact.surfaceY = ToFxp(EvalSurfaceYUnits(wrappedZ));
        outContact.normal = Vector3D(0.0, -1.0, 0.0);
        return true;
    }

private:
    static constexpr int32_t kRoadHalfWidthUnits = 280;
    static constexpr int32_t kLoopLengthUnits = 2048;

    static int32_t ToIntUnits(const Fxp& value)
    {
        return value.RawValue() >> 16;
    }

    static Fxp ToFxp(int32_t units)
    {
        return Fxp::BuildRaw(units << 16);
    }

    static bool IsInsideRoad(int32_t xUnits)
    {
        const int32_t absX = (xUnits < 0) ? -xUnits : xUnits;
        return absX <= kRoadHalfWidthUnits;
    }

    static int32_t WrapLoopZ(int32_t zUnits)
    {
        int32_t wrapped = zUnits % kLoopLengthUnits;
        if (wrapped < 0) wrapped += kLoopLengthUnits;
        return wrapped;
    }

    static int32_t LerpInt(int32_t fromValue, int32_t toValue, int32_t t, int32_t span)
    {
        if (span <= 0) return toValue;
        return fromValue + ((toValue - fromValue) * t) / span;
    }

    static int32_t EvalSurfaceYUnits(int32_t wrappedZ)
    {
        if (wrappedZ < 256) return 180; // reta
        if (wrappedZ < 512) return LerpInt(180, 128, wrappedZ - 256, 256); // subida
        if (wrappedZ < 768) return 128; // topo
        if (wrappedZ < 1024) return LerpInt(128, 268, wrappedZ - 768, 256); // descida longa
        if (wrappedZ < 1280) return 268; // vale
        if (wrappedZ < 1536) return LerpInt(268, 192, wrappedZ - 1280, 256); // retorno
        return 192;
    }

    static int32_t SegmentIdFromZ(int32_t wrappedZ)
    {
        // 32 segmentos logicos (64 unidades cada) apenas para telemetria.
        return (wrappedZ / 64) + 1;
    }
};

class PocGameplayTick final : public Game::IGameplayTick
{
public:
    using Fxp = SRL::Math::Types::Fxp;

    void Tick(Game::GameplayFrameState& ioFrameState, const Game::ITrackCollisionQuery* trackQuery) override
    {
        if (!spawnInitialized_)
        {
            spawnPosition_ = ioFrameState.carWorldPosition;
            spawnYawDeg_ = 180;
            ioFrameState.carYawDeg = spawnYawDeg_;
            spawnInitialized_ = true;
        }

        ioFrameState.phase = Game::GameplayFrameState::RacePhase::Running;
        // Manual-only throttle: movement happens only by input (C/B).
        ioFrameState.wheelsSpinning =
            (ioFrameState.throttle > 0) || ioFrameState.braking;

        int32_t segmentId = -1;
        Vector3D surfaceNormal{};
        if (trackQuery)
        {
            (void)trackQuery->Sample(ioFrameState.carWorldPosition, surfaceNormal, segmentId);
        }
        ioFrameState.activeSegmentId = segmentId;

        const Fxp lateralDrift = (ioFrameState.carWorldPosition.X - spawnPosition_.X).Abs();
        if (lateralDrift > kMaxLateralDrift)
        {
            ioFrameState.resetRequested = true;
            ioFrameState.respawnPosition = spawnPosition_;
            ioFrameState.respawnYawDeg = spawnYawDeg_;
            ioFrameState.checkpointsPassed = 0;
        }
    }

private:
    static constexpr Fxp kMaxLateralDrift = Fxp::BuildRaw(640 << 16);

    Vector3D spawnPosition_{0.0, 0.0, 0.0};
    int32_t spawnYawDeg_ = 180;
    bool spawnInitialized_ = false;
};

static int RunPhysicsPocMode(const GameMenu::Selection& selection)
{
    // Test mode fixed to Track + Car to avoid accidental A/B scenario lock.
    const bool renderTrack = true;
    const bool renderCar = true;
    const bool renderAxes = false;
    // BG is deferred until AFTER the visual belt is Ready, then gated on LWR
    // free/largest-block (same thresholds as BackgroundManager::Update retry).
    // Never Init sky before trackSystem.Initialize — that starved the belt.
    bool enableBg = false;
    const bool logCar = kCarLogs;
    const bool logTrack = kEnableRuntimeStatsLogs;
    const char* scenarioName = "trk+car";

    auto LogPocRam = [](int row, const char* tag)
    {
        if constexpr (kEnableRuntimeStatsLogs)
        {
            const auto hwr = SRL::Memory::HighWorkRam::GetReport();
            const auto lwr = SRL::Memory::LowWorkRam::GetReport();
            const auto crt = SRL::Memory::CartRam::GetReport();
            MLOG(0, row, "%s H:%lu L:%lu C:%lu",
                 tag,
                 static_cast<unsigned long>(hwr.FreeSize),
                 static_cast<unsigned long>(lwr.FreeSize),
                 static_cast<unsigned long>(crt.FreeSize));
        }
    };

    MLOG(1, 3, "POC FISICA MODE");
    MLOG(1, 4, "POC AB mode:%s trk:%u car:%u",
         scenarioName,
         static_cast<unsigned>(renderTrack ? 1u : 0u),
         static_cast<unsigned>(renderCar ? 1u : 0u));

    const bool cartOk = (SRL::Memory::CartRam::GetReport().TotalSize > 0);
    bool cartOkFlag = cartOk;
    if (!cartOk)
    {
        MLOG(1, 4, "Cart DRAM ausente");
    }

    Game::ProjectVoiceRouter projectVoiceRouter;
    Game::CarAudioSystem audioEvents;
    audioEvents.SetVoiceRouter(projectVoiceRouter);
    audioEvents.Initialize();

    // Classic chase FOV (anti-warp without losing car framing).
    constexpr float kCameraFovDeg = 30.0f;
    SRL::Scene3D::SetPerspective(Angle::FromDegrees(kCameraFovDeg));

    // Sky via VDP2
    SRL::VDP2::SetBackColor(HighColor::FromRGB555(0, 31, 31));
    SRL::VDP2::NBG3::SetPriority(SRL::VDP2::Priority::Layer7);

    // Load this small VDP2 atlas before the 20-segment belt consumes HWR.
    static SpeedometerSystem speedometer;
    const bool speedometerReady = kEnableSpeedometerHud &&
        speedometer.Initialize(selection.mode->id == GameMenu::Mode::TimeAttack);
    SRL::Debug::Print(0, 0, "SPD:%u", static_cast<unsigned>(speedometer.StatusCode()));
    static MinimapSystem minimap;
    const bool minimapReady = kEnableMinimapHud && minimap.Initialize();
    if (!minimapReady) SRL::VDP2::NBG1::ScrollDisable();

    BackgroundManager bgManager;
    bool bgReady = false;
    const char* skyPaths[] = {
        "cd/data/ceup.tga",
        "cd/data/CEUP.TGA",
        "data/CEUP.TGA",
        "CEUP.TGA",
        "ceup.tga",
        "CEUP.TGA;1",
        "ceup.tga;1",
        "/CD/DATA/CEUP.TGA"
    };
    const size_t skyPathCount = sizeof(skyPaths) / sizeof(skyPaths[0]);
    // Normal POC keeps the original car-first order. Detailed phase telemetry
    // needs a little more resident HWR, so that profile reserves the track first
    // and leaves the live car in the 4 MB Cart RAM.

    CameraSystem cameraSystem;
    cameraSystem.SetDebugLogsEnabled(false);
    // Rigid + speed-scaled follow blend: camera keeps pace with the car (see CameraFollowBlendRaw).
    cameraSystem.SetChaseResponsePreset(CameraSystem::ChaseResponsePreset::Rigid);
    cameraSystem.SetChaseNearFollowDistance(268);

    const char* const* carPaths = selection.car->paths;
    const size_t carPathCount = selection.car->pathCount;
    // Keep the car in Cart RAM before loading the 20-segment track window.
    // HWR is the tight pool at boot; Cart RAM still has ample headroom.
    constexpr bool kPocUseWramCar = false;
    AppState::Set(AppState::Stage::CarLoad, 0);
    CarPipeline carPipe{};
    if (renderCar)
    {
        carPipe = LoadCarPipeline(carPaths,
                                  carPathCount,
                                  kPocUseWramCar,
                                  kCarGouraudOffset);
    }
    ModelObject* carPtr = carPipe.ActiveModel();
    bool carValid = carPipe.Loaded();
    const bool carLoadedBeforeTrack = carValid;
    LogPocRam(8, "RAM car");

    Vector3D lightDirection = Vector3D(0.35, -0.15, 0.35);
    CarLodAssets carLods{};
    if (renderCar && carValid) carLods.Initialize(lightDirection);
    SRL::Types::HighColor lightColor = SRL::Types::HighColor::FromRGB555(31, 31, 31);
    SRL::Scene3D::SetDirectionalLight(lightDirection);
    SRL::Scene3D::LightSetColor(lightColor);

    // BG intentionally skipped here — wait for belt Ready + LWR headroom below.
    LogPocRam(9, "RAM bg-");

    static TrackSystem trackSystem;
    // One Slave job per frame: physics writes a pose packet while the Master
    // draws the pose published last frame. Track producer stays on the Master
    // (20 handles). Lockstep stays off so the Master does not spin-wait.
    // PCM and VDP2 scroll still run on the Master when the pose is published.
    constexpr bool kPocEnableSlaveSimulation = true;
    constexpr bool kPocSlaveSimulationLockstep = false;
    const bool kPocEnableTrackSlave = false;
    constexpr bool kPocEnableCarPrepareSlave = false;
    trackSystem.SetRuntimeStatsLogsEnabled(kEnableRuntimeStatsLogs);
    TrackSystem::Config trackConfig{};
    trackConfig.initialSegments = static_cast<uint16_t>(TrackLodConfig::kVisibleSegments);
    trackConfig.minSegments = static_cast<uint16_t>(TrackLodConfig::kVisibleSegments);
    trackConfig.initialMeshes = 512u;
    trackConfig.initialFaces =
        static_cast<uint32_t>((SGL_MAX_POLYGONS > 64) ? (SGL_MAX_POLYGONS - 64) : SGL_MAX_POLYGONS);
    trackConfig.useSlave = kPocEnableTrackSlave;
    bool trackSystemReady = false;
    if (renderTrack)
    {
        SRL::Cd::ChangeDir((const char*)0);
        trackSystemReady = trackSystem.Initialize(trackConfig);
    }
    LogPocRam(10, trackSystemReady ? "RAM trk+" : "RAM trk-");
    MLOG(1, 5, "POC TRK rd:%u sg:%u",
         trackSystemReady ? 1u : 0u,
         static_cast<unsigned>(trackSystem.SegmentCount()));

    if (renderCar && !carValid)
    {
        // Retry a failed early car load after the track is ready.
        carPipe = LoadCarPipeline(carPaths,
                                  carPathCount,
                                  kPocUseWramCar,
                                  kCarGouraudOffset);
        carPtr = carPipe.ActiveModel();
        carValid = carPipe.Loaded();
        if (carValid) carLods.Initialize(lightDirection);
    }

    if (trackSystemReady && carValid && !carLoadedBeforeTrack)
    {
        // Only a car loaded after the track needs its later texture slots
        // protected from the track heap reset.
        trackSystem.RebaseTrackTextureHeapBase();
    }

    // Deferred BG: after belt+TCOL, only if LWR can host panorama staging.
    if (trackSystemReady)
    {
        const auto lwr = SRL::Memory::LowWorkRam::GetReport();
        const size_t largestLwrBlock = SRL::Memory::LowWorkRam::GetLargestFreeBlockSize();
        constexpr size_t kMinBgLwrBytes = 96u * 1024u;
        constexpr size_t kMinBgLwrBlockBytes = 48u * 1024u;
        if (lwr.FreeSize >= kMinBgLwrBytes && largestLwrBlock >= kMinBgLwrBlockBytes)
        {
            AppState::Set(AppState::Stage::BackgroundInit, 0);
            SRL::Cd::ChangeDir((const char*)0);
            bgReady = bgManager.Init(skyPaths, skyPathCount);
            enableBg = bgReady;
        }
        SRL::Debug::Print(1, 5, "BG def ok:%u lf:%u lb:%u",
                          bgReady ? 1u : 0u,
                          static_cast<unsigned>(lwr.FreeSize),
                          static_cast<unsigned>(largestLwrBlock));
    }

    bool carWasSmooth = false;
    bool isSmoothMesh = false;
    uint32_t faceCount = 0;
    uint32_t vertexCount = 0;
    uint32_t meshCount = 0;
    if (renderCar)
    {
        SyncLoadedCarState(carPtr,
                           carValid,
                           logCar,
                           carWasSmooth,
                           isSmoothMesh,
                           faceCount,
                           vertexCount,
                           meshCount);
    }
    else
    {
        carPtr = nullptr;
        carValid = false;
    }
    if constexpr (kLog)
    {
        const bool activeFromWram = (carPipe.wramCopy.get() != nullptr) &&
                                    (carPipe.ActiveModel() == carPipe.wramCopy.get());
        MLOG(1, 6, "POC CAR2 ok:%u src:%s m:%u f:%u v:%u sm:%u",
             carValid ? 1u : 0u,
             activeFromWram ? "WRAM" : "CART",
             static_cast<unsigned>(meshCount),
             static_cast<unsigned>(faceCount),
             static_cast<unsigned>(vertexCount),
             isSmoothMesh ? 1u : 0u);
    }

    Vector3D modelCenter = ComputeCarModelCenter(carPtr, meshCount, isSmoothMesh);
    Vector3D modelOffset(-modelCenter.X, -modelCenter.Y, -modelCenter.Z);
    Vector3D trackSegOffset(0.0, 0.0, 0.0);

    Vector3D carWorldPosition(Fxp::BuildRaw(kFallbackSpawnX << 16),
                              Fxp::BuildRaw(kFallbackSpawnY << 16),
                              Fxp::BuildRaw(kFallbackSpawnZ << 16));
    (void)ResolveInitialCarSpawn(trackSystem,
                                 trackSystemReady,
                                 trackSegOffset,
                                 carWorldPosition);
    TrackCollisionQueryFromSystem trackCollision(&trackSystem, &trackSegOffset);
    PocTrackCollisionQuery pocTrackCollision{};
    Game::ITrackCollisionQuery* collisionQuery =
        trackSystemReady
            ? static_cast<Game::ITrackCollisionQuery*>(&trackCollision)
            : static_cast<Game::ITrackCollisionQuery*>(&pocTrackCollision);
    if (trackSystemReady)
    {
        // Keep camera 2 far enough from the car for track visibility tests.
        cameraSystem.SetChaseNearFollowDistance(268);
    }

    auto sbaBootstrap = LoadSbaShadowBootstrapAssetsIfEnabled(renderCar);
    auto bootstrapCar = BuildBootstrapCarRuntimeState(carPtr,
                                                      carValid,
                                                      isSmoothMesh,
                                                      meshCount,
                                                      faceCount,
                                                      modelCenter,
                                                      lightDirection,
                                                      cameraSystem,
                                                      carWorldPosition);
    auto carSystem = std::move(bootstrapCar.carSystem);

    RenderPipeline renderPipeline;
    SRL::Math::Types::Vector3D minV{};
    SRL::Math::Types::Vector3D maxV{};
    ComputeCarModelBounds(carPtr, meshCount, isSmoothMesh, minV, maxV);

    HudSystem hudSystem;
    hudSystem.Initialize(faceCount, vertexCount, meshCount, isSmoothMesh, modelCenter, minV, maxV);
    if (speedometerReady) hudSystem.SetSpeedometer(&speedometer);
    if (minimapReady) hudSystem.SetMinimap(&minimap);

    // Ride height: Tunables::kRideHeightOffset only (~−0.09).
    // 16-04 −0.0625 bury · 16-17 −0.125 float · mid plant.

    Game::SimpleCarPhysics carPhysics;
    Game::SimpleGameplayTick gameplayTick;

    const bool enableRuntimeSimulation = true;
    GameLoopSystem::Context loopContext = BuildGameLoopContext(&cartOkFlag,
                                                               enableBg,
                                                               renderTrack,
                                                               renderCar,
                                                               renderAxes,
                                                               trackSystemReady,
                                                               logTrack,
                                                               logCar,
                                                               false,
                                                               kEnableMinimalFpsOverlay,
                                                               kPocEnableSlaveSimulation,
                                                               kPocSlaveSimulationLockstep,
                                                               kPocEnableCarPrepareSlave,
                                                               false,
                                                               faceCount,
                                                               vertexCount,
                                                               trackSegOffset,
                                                               modelOffset,
                                                               carWorldPosition,
                                                               lightDirection,
                                                               bgManager,
                                                               cameraSystem,
                                                               trackSystem,
                                                               carSystem,
                                                               sbaBootstrap.renderer.get(),
                                                               sbaBootstrap.loaded,
                                                               true,
                                                               sbaBootstrap.meshCount,
                                                               sbaBootstrap.faceCount,
                                                               renderPipeline,
                                                               hudSystem,
                                                               enableRuntimeSimulation,
                                                               GameMenu::StartsAutoLap(selection.mode->id),
                                                               false,
                                                               collisionQuery,
                                                               static_cast<Game::ICarPhysics*>(&carPhysics),
                                                               static_cast<Game::IGameplayTick*>(&gameplayTick),
                                                               static_cast<Game::IAudioEvents*>(&audioEvents));
    loopContext.SetRailAutoLapEnabled(GameMenu::StartsRailAutoLap(selection.mode->id));
    loopContext.SetFastRaceEnabled(GameMenu::StartsFastRace(selection.mode->id));
    loopContext.carLod2Renderer = carLods.renderer2.get();
    loopContext.carLod3Renderer = carLods.renderer3.get();
    if (GameMenu::UsesTimeAttackSession(selection.mode->id))
    {
        loopContext.timeAttackLaps = TIME_ATTACK_LAPS;
        loopContext.timeAttackStartSegment = selection.track->startLineSegmentId;
        loopContext.timeAttackRecordCourseTicks = &g_timeAttackRecordCourseTicks;
        loopContext.SetTimeAttackEnabled(trackSystemReady);
    }
    MLOG(1, 7, "POC SH2 trk:%u sim:%u lock:%u cpr:%u",
         static_cast<unsigned>(kPocEnableTrackSlave ? 1u : 0u),
         static_cast<unsigned>(kPocEnableSlaveSimulation ? 1u : 0u),
         static_cast<unsigned>(kPocSlaveSimulationLockstep ? 1u : 0u),
         static_cast<unsigned>(kPocEnableCarPrepareSlave ? 1u : 0u));

    GameLoopSystem gameLoop(loopContext);
    AppState::Set(AppState::Stage::LoopStart, 0);
    return gameLoop.RunForever();
}

class GameApp {
public:
    // Inicializa engine, carrega recursos e executa o loop principal.
    int Run();
};


int GameApp::Run()

{
    AppState::Set(AppState::Stage::CoreInit, 0);

    SRL::Core::Initialize(HighColor(0x10, 0x20, 0x18));
    slIntFunction(SafeVblankNoEvent);
    AppState::PresentOverlay(2);

    auto PrintBootRam = [](int row, const char* tag)
    {
        const auto hwr = SRL::Memory::HighWorkRam::GetReport();
        const auto lwr = SRL::Memory::LowWorkRam::GetReport();
        const auto crt = SRL::Memory::CartRam::GetReport();
        SRL::Debug::Print(0, row, "%s hf:%lu lf:%lu cf:%lu",
                          tag,
                          static_cast<unsigned long>(hwr.FreeSize),
                          static_cast<unsigned long>(lwr.FreeSize),
                          static_cast<unsigned long>(crt.FreeSize));
    };
    if constexpr (kEnableRuntimeStatsLogs)
    {
        PrintBootRam(0, "RAM boot");
    }

    GameMenu::Selection selection{};
#if GAME_MENU_ENABLED
    selection = GameMenu::Run(SRL_AppGetVblankCounter);
#endif

    if constexpr (kPhysicsPocMode)
    {
        return RunPhysicsPocMode(selection);
    }

    const bool logCar = kCarLogs;
    const bool logTrack = kEnableRuntimeStatsLogs;
    // Log inicial simples do Cart e HWR
    auto crep = SRL::Memory::CartRam::GetReport();
    // SRL::Debug::Print(0, 0, "CRT ok:%d free:%d total:%d", crep.TotalSize > 0 ? 1 : 0, (int)crep.FreeSize, (int)crep.TotalSize);
    auto rep = SRL::Memory::HighWorkRam::GetReport();
    // SRL::Debug::Print(0, 1, "HWR free:%d total:%d", (int)rep.FreeSize, (int)rep.TotalSize);
    const bool cartOk = Game::MemoryBudgetRuntimeBridge::ShouldPreferCartForCdStaging();

    Game::ProjectVoiceRouter projectVoiceRouter;
    Game::CarAudioSystem audioEvents;
    audioEvents.SetVoiceRouter(projectVoiceRouter);
    audioEvents.Initialize();

    // Teste simples: escreve string na HWR e l^ de volta (VDP2 debug)
    const char testMsg[] = "Cart DRAM OK";
    int32_t hwrBeforeStr = SRL::Memory::CartRam::GetFreeSpace();
    size_t testLen = sizeof(testMsg); // inclui terminador
    char* hwrStr = nullptr;
    if (cartOk)
    {
        hwrStr = reinterpret_cast<char*>(SRL::Memory::CartRam::Malloc(testLen));
    }
    if (hwrStr)
    {
        for (size_t i = 0; i < testLen; ++i) hwrStr[i] = testMsg[i];
        int32_t hwrAfterStr = SRL::Memory::CartRam::GetFreeSpace();
        // MLOG(0, 6, "CRT addr:%08lx", (unsigned long)hwrStr);
        // MLOG(0, 7, "CRT free b:%d", hwrBeforeStr);
        // MLOG(0, 8, "CRT free a:%d", hwrAfterStr);
        // MLOG(0, 9, "CRT txt:%s", hwrStr);
    }
    else
    {
    // silencia logs do teste HWR
    }

    const bool renderTrack = true; // pista habilitada
    const bool renderCar = true; // carro habilitado
    const bool loadCarAfterTrack = true; // mantem fluxo padrao de carga da pista
    const bool enableTrackSlaveProducer = false; // Slave slot belongs to the physics packet
    const bool forceSolidCarWhenTrack = false; // desativado: pode causar comando invalido na VDP1
    const bool renderAxes = false; // desliga eixos de debug

        // Carrega carro na DRAM do cart (somente se renderCar estiver ativo)
    const char* const* carPaths = selection.car->paths;
    const size_t carPathCount = selection.car->pathCount;
    // Keep an independent WRAM copy of CAR1.NYA to isolate car rendering from
    // track Cart RAM streaming activity.
    const bool useCartCopyPipeline = true; // cart + WRAM copy
    AppState::Set(AppState::Stage::CarLoad, 0);
    CarPipeline carPipe{};
    if (renderCar && !loadCarAfterTrack)
    {
        carPipe = LoadCarPipeline(carPaths, carPathCount, useCartCopyPipeline, kCarGouraudOffset);
    }

    ModelObject* carPtr = carPipe.ActiveModel();
    bool carValid = carPipe.Loaded();
// Se faltar cart, travamos o loop exibindo a mensagem
    bool cartOkFlag = cartOk;
    SRL::Math::Types::Vector3D trackSegOffset(0, 0, 0);

    bool carWasSmooth = false;
    bool isSmoothMesh = false;
    uint32_t faceCount = 0;
    uint32_t vertexCount = 0;
    uint32_t meshCount = 0;
    SyncLoadedCarState(carPtr, carValid, logCar, carWasSmooth, isSmoothMesh, faceCount, vertexCount, meshCount);
    if constexpr (kLog)
    {
        const bool activeFromWram = (carPipe.wramCopy.get() != nullptr) &&
                                    (carPipe.ActiveModel() == carPipe.wramCopy.get());
        MLOG(1, 11, "CAR ok:%u src:%s m:%u f:%u v:%u sm:%u",
             carValid ? 1u : 0u,
             activeFromWram ? "WRAM" : "CART",
             static_cast<unsigned>(meshCount),
             static_cast<unsigned>(faceCount),
             static_cast<unsigned>(vertexCount),
             isSmoothMesh ? 1u : 0u);
    }

    auto sbaBootstrap = LoadSbaShadowBootstrapAssetsIfEnabled(renderCar);
    // MLOG(1, 1, "CAR1.NYA load (smooth flag:%d)", carWasSmooth ? 1 : 0);

    if constexpr (kCarLogs)
    {
        MLOG(1, 10, "CarPipeline OK ptr:%08lx faces:%u verts:%u meshes:%u smooth:%d",
             (unsigned long)carPtr,
             faceCount,
             vertexCount,
             meshCount,
             isSmoothMesh ? 1 : 0);
    }

    // Simple frustum

    // Narrower FOV: reduces near-edge asphalt distortion while keeping track readability.
    constexpr float kCameraFovDeg = 30.0f;
    SRL::Scene3D::SetPerspective(Angle::FromDegrees(kCameraFovDeg));



    // Sky via VDP2 (componente reutilizavel)
    // Camada base (back screen) em azul celeste.
    SRL::VDP2::SetBackColor(HighColor::FromRGB555(0, 31, 31));
    // Mantem configuracao padrao de prioridades da engine para evitar ocultar NBG3/HUD.
    SRL::VDP2::NBG3::SetPriority(SRL::VDP2::Priority::Layer7);

    static SpeedometerSystem speedometer;
    const bool speedometerReady = kEnableSpeedometerHud &&
        speedometer.Initialize(selection.mode->id == GameMenu::Mode::TimeAttack);
    SRL::Debug::Print(0, 0, "SPD:%u", static_cast<unsigned>(speedometer.StatusCode()));
    static MinimapSystem minimap;
    const bool minimapReady = kEnableMinimapHud && minimap.Initialize();
    if (!minimapReady) SRL::VDP2::NBG1::ScrollDisable();



    const bool enableBg = true; // background VDP2 ativo para teste
    AppState::Set(AppState::Stage::BackgroundInit, 0);
    BackgroundManager bgManager;
    bool bgReady = false;
    const char* skyPaths[] = {
        "cd/data/ceup.tga",
        "cd/data/CEUP.TGA",
        "data/CEUP.TGA",
        "CEUP.TGA",
        "ceup.tga",
        "CEUP.TGA;1",
        "ceup.tga;1",
        "/CD/DATA/CEUP.TGA"
    };
    const size_t skyPathCount = sizeof(skyPaths) / sizeof(skyPaths[0]);
    if (enableBg)
    {
        SRL::Cd::ChangeDir((const char*)0);
        bgReady = bgManager.Init(skyPaths, skyPathCount);
    }
    if constexpr (kEnableRuntimeStatsLogs)
    {
        PrintBootRam(1, "RAM bg  ");
    }

    // Camera system owns camera state, tuning and input workflow.
    CameraSystem cameraSystem;
    cameraSystem.SetDebugLogsEnabled(false);

    Vector3D lightDirection = Vector3D(0.35, -0.15, 0.35);
    SRL::Types::HighColor lightColor = SRL::Types::HighColor::FromRGB555(31, 31, 31);

    SRL::Scene3D::SetDirectionalLight(lightDirection);
    SRL::Scene3D::LightSetColor(lightColor);



    // Prepare Gouraud/light tables after track init, so track-only mode still gets lighting.
    std::vector<HighColor> workTable;
    std::vector<uint8_t> vertWork;
    std::vector<HighColor> trackWorkTable;
    std::vector<uint8_t> trackVertWork;



    // Center of model from bounds to keep imported cars in camera view.
    Vector3D modelCenter = ComputeCarModelCenter(carPtr, meshCount, isSmoothMesh);
    Vector3D modelOffset(-modelCenter.X, -modelCenter.Y, -modelCenter.Z);
    Vector3D carWorldPosition(Fxp::BuildRaw(kFallbackSpawnX << 16),
                              Fxp::BuildRaw(kFallbackSpawnY << 16),
                              Fxp::BuildRaw(kFallbackSpawnZ << 16));

    AppState::Set(AppState::Stage::TrackInit, 0);
    // Keep TrackSystem out of the main thread stack.
    // Its runtime state is large and stack growth can corrupt return addresses on SH2.
    static TrackSystem trackSystem;
    trackSystem.SetRuntimeStatsLogsEnabled(kEnableRuntimeStatsLogs);
    TrackSystem::Config trackConfig{};
    // Fixed visible budget and LOD split come from track_lod_config.hpp.
    trackConfig.initialSegments = static_cast<uint16_t>(TrackLodConfig::kVisibleSegments);
    trackConfig.minSegments = static_cast<uint16_t>(TrackLodConfig::kVisibleSegments);
    // Keep per-frame SGL submissions under compile-time work area limits.
    trackConfig.initialMeshes = 512;
    trackConfig.initialFaces = static_cast<uint32_t>((SGL_MAX_POLYGONS > 64) ? (SGL_MAX_POLYGONS - 64) : SGL_MAX_POLYGONS);
    trackConfig.useSlave = enableTrackSlaveProducer;
    SRL::Cd::ChangeDir((const char*)0);
    const bool trackSystemReady = renderTrack ? trackSystem.Initialize(trackConfig) : false;
    (void)ResolveInitialCarSpawn(trackSystem,
                                 trackSystemReady,
                                 trackSegOffset,
                                 carWorldPosition);
    if constexpr (kEnableRuntimeStatsLogs)
    {
        PrintBootRam(2, "RAM trk ");
    }
    if (enableBg)
    {
        if (!bgManager.loaded)
        {
            SRL::Cd::ChangeDir((const char*)0);
            const bool bgReadyAfterTrack = bgManager.Init(skyPaths, skyPathCount);
            bgReady = bgReady || bgReadyAfterTrack;
        }
    }
    if (renderTrack && trackSystemReady)
    {
        // Keep camera 2 far enough from the car for track visibility tests.
        cameraSystem.SetChaseNearFollowDistance(268);
    }
    if (renderCar && loadCarAfterTrack)
    {
        constexpr size_t kMinHighWorkRamForCarLoad = 128u * 1024u;
        const size_t hwrFreeBeforeCarLoad = SRL::Memory::HighWorkRam::GetFreeSpace();
        if (hwrFreeBeforeCarLoad <= kMinHighWorkRamForCarLoad)
        {
            if (logCar)
            {
                MLOG(0, 7, "Car load low HWR:%lu (continuing)", (unsigned long)hwrFreeBeforeCarLoad);
            }
        }

        AppState::Set(AppState::Stage::CarLoad, 1);
        SRL::Cd::ChangeDir((const char*)0);
        carPipe = LoadCarPipeline(carPaths, carPathCount, useCartCopyPipeline, kCarGouraudOffset);
        carPtr = carPipe.ActiveModel();
        carValid = carPipe.Loaded();
        SyncLoadedCarState(carPtr, carValid, logCar, carWasSmooth, isSmoothMesh, faceCount, vertexCount, meshCount);
        // Boot-time RAM snapshot for car load disabled to keep runtime HUD focused
        // on track streaming and slide diagnostics.

        // Recompute model center now that car was loaded after track textures.
        modelCenter = ComputeCarModelCenter(carPtr, meshCount, isSmoothMesh);
        modelOffset = Vector3D(-modelCenter.X, -modelCenter.Y, -modelCenter.Z);
    }
    CarLodAssets carLods{};
    if (renderCar && carValid) carLods.Initialize(lightDirection);
    if (renderTrack && trackSystemReady && renderCar && carValid)
        trackSystem.RebaseTrackTextureHeapBase();
    if (renderTrack && renderCar && forceSolidCarWhenTrack && carValid && carPtr)
    {
        carPtr->ForceSolidColorPreserveDisplay(SRL::Types::HighColor::FromRGB555(20, 20, 20));
        MLOG(1, 18, "Car force solid ON");
    }
    // Track auto alignment disabled for raw NYA validation.
    // Keep offset at zero while testing exported segments.
    (void)trackSystemReady;
    AppState::PresentOverlay(2);

    // Real-time gouraud/light pool DISABLED.
    // Car and track are forced unlit + drawn with slPutPolygon (flat). Using
    // LightInitGouraudTable + slPutPolygonX made car shading track how many
    // track faces were submitted as segments left the camera.
    const bool enableSmoothLighting = false;
    (void)workTable;
    (void)vertWork;
    (void)shadingTable;
    (void)carWasSmooth;
    SRL::Scene3D::SetDirectionalLight(lightDirection);
    SRL::Scene3D::LightSetColor(lightColor);

    auto bootstrapCar = BuildBootstrapCarRuntimeState(carPtr,
                                                      carValid,
                                                      isSmoothMesh,
                                                      meshCount,
                                                      faceCount,
                                                      modelCenter,
                                                      lightDirection,
                                                      cameraSystem,
                                                      carWorldPosition,
                                                      &sbaBootstrap.decision);
    auto carSystem = std::move(bootstrapCar.carSystem);
    if (carSystem)
    {
        const auto& visualYawSetup = bootstrapCar.visualYawSetup;
        if constexpr (kLog)
        {
            SRL::Debug::Print(1, 12, "CAR fwd:%s off:%d y:%d m6v:%u m6f:%u",
                              DescribeCarBootstrapVisualYawSource(visualYawSetup),
                              static_cast<int>(visualYawSetup.visualYawOffsetDeg),
                              static_cast<int>(visualYawSetup.debugYawDeg),
                              static_cast<unsigned>(visualYawSetup.markerVerts),
                              static_cast<unsigned>(visualYawSetup.markerFaces));
        }
        if constexpr (kCarLogs)
        {
            MLOG(1, 12, "CarSystem criado ptr:%08lx valid:%d",
                 (unsigned long)carSystem.get(),
                 carSystem->Valid() ? 1 : 0);
        }
    }
    RenderPipeline renderPipeline;
    // Compute bounds for debugging
    SRL::Math::Types::Vector3D minV{};
    SRL::Math::Types::Vector3D maxV{};
    ComputeCarModelBounds(carPtr, meshCount, isSmoothMesh, minV, maxV);
    {
        // Camera 2 calibration baseline requested:
        // CAM2 off x:0 y:-20 z:-144
        constexpr int16_t kCam2BehindUnits = 268;
        // Rigid + speed-scaled follow blend: camera keeps pace with the car (see CameraFollowBlendRaw).
    cameraSystem.SetChaseResponsePreset(CameraSystem::ChaseResponsePreset::Rigid);
        cameraSystem.SetChaseNearFollowDistance(kCam2BehindUnits);
    }



    HudSystem hudSystem;
    hudSystem.Initialize(faceCount, vertexCount, meshCount, isSmoothMesh, modelCenter, minV, maxV);
    if (speedometerReady) hudSystem.SetSpeedometer(&speedometer);
    if (minimapReady) hudSystem.SetMinimap(&minimap);
    TrackCollisionQueryFromSystem trackCollision(&trackSystem, &trackSegOffset);

    // Ride height: Tunables::kRideHeightOffset only (~−0.09).
    // 16-04 −0.0625 bury · 16-17 −0.125 float · mid plant.

    Game::SimpleCarPhysics carPhysics;
    Game::SimpleGameplayTick gameplayTick;
    // Slave writes the next pose. Master draws the published pose. No lockstep wait.
    const bool enableRuntimeSimulation = true;
    const bool enableSlaveSimulation = true;
    const bool slaveSimulationLockstep = false;
    const bool enableSlaveForCarPrepare = false;

    GameLoopSystem::Context loopContext = BuildGameLoopContext(&cartOkFlag,
                                                               enableBg,
                                                               renderTrack,
                                                               renderCar,
                                                               renderAxes,
                                                               trackSystemReady,
                                                               logTrack,
                                                               logCar,
                                                               kEnableRuntimeStatsLogs,
                                                               kEnableMinimalFpsOverlay,
                                                               enableSlaveSimulation,
                                                               slaveSimulationLockstep,
                                                               enableSlaveForCarPrepare,
                                                               enableSmoothLighting,
                                                               faceCount,
                                                               vertexCount,
                                                               trackSegOffset,
                                                               modelOffset,
                                                               carWorldPosition,
                                                               lightDirection,
                                                               bgManager,
                                                               cameraSystem,
                                                               trackSystem,
                                                               carSystem,
                                                               sbaBootstrap.renderer.get(),
                                                               sbaBootstrap.loaded,
                                                               true,
                                                               sbaBootstrap.meshCount,
                                                               sbaBootstrap.faceCount,
                                                               renderPipeline,
                                                               hudSystem,
                                                               enableRuntimeSimulation,
                                                               GameMenu::StartsAutoLap(selection.mode->id),
                                                               GameMenu::AllowsAutoLapInputToggle(selection.mode->id),
                                                               static_cast<Game::ITrackCollisionQuery*>(&trackCollision),
                                                               static_cast<Game::ICarPhysics*>(&carPhysics),
                                                               static_cast<Game::IGameplayTick*>(&gameplayTick),
                                                               static_cast<Game::IAudioEvents*>(&audioEvents));
    loopContext.SetRailAutoLapEnabled(GameMenu::StartsRailAutoLap(selection.mode->id));
    loopContext.SetFastRaceEnabled(GameMenu::StartsFastRace(selection.mode->id));
    loopContext.carLod2Renderer = carLods.renderer2.get();
    loopContext.carLod3Renderer = carLods.renderer3.get();
    if (GameMenu::UsesTimeAttackSession(selection.mode->id))
    {
        loopContext.timeAttackLaps = TIME_ATTACK_LAPS;
        loopContext.timeAttackStartSegment = selection.track->startLineSegmentId;
        loopContext.timeAttackRecordCourseTicks = &g_timeAttackRecordCourseTicks;
        loopContext.SetTimeAttackEnabled(trackSystemReady);
    }

    GameLoopSystem gameLoop(loopContext);
    AppState::Set(AppState::Stage::LoopStart, 0);
    return gameLoop.RunForever();

}

int main()
{
    GameApp app;
    return app.Run();
}
























