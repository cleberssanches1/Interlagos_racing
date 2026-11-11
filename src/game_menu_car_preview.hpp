#pragma once

#include <cstddef>
#include <cstdint>

#include <srl.hpp>

#include "game_menu_catalog.hpp"
#include "modelObject.hpp"

namespace GameMenu
{
// The preview is the only VDP1 texture owner between this snapshot and Close().
// ModelObject releases its meshes, but deliberately does not reclaim its textures.
class CarPreview
{
    using Fxp = SRL::Math::Types::Fxp;
    using Angle = SRL::Math::Types::Angle;
    using Vector3D = SRL::Math::Types::Vector3D;

public:
    ~CarPreview() { Close(); }

    bool Open(const CarEntry& car, uint32_t tick)
    {
        Close();
        textureBase_ = SRL::VDP1::GetTextureCount();
        ownsTextures_ = true;
        startTick_ = tick;
        if (!car.previewPaths || car.previewPathCount == 0u) return false;

        SRL::Cd::ChangeDir((const char*)0);
        const char* path = nullptr;
        for (size_t i = 0; i < car.previewPathCount; ++i)
        {
            SRL::Cd::File candidate(car.previewPaths[i]);
            if (candidate.Exists())
            {
                path = car.previewPaths[i];
                break;
            }
        }
        if (!path) return false;

        model_ = new ModelObject(path);
        if (!model_ || model_->GetMeshCount() == 0u || model_->GetFaceCount() == 0u)
        {
            Close();
            return false;
        }

        model_->ForceUnlitKeepTextures();
        // The preview rotates through every angle; keep the textured back of
        // each CSEL face visible without changing the in-race car models.
        model_->ForceDoubleSided();
        ComputePlacement();
        SRL::Scene3D::SetPerspective(Angle::FromDegrees(Fxp::BuildRaw(45 << 16)));
        return true;
    }

    void Close()
    {
        if (!ownsTextures_) return;
        if (model_)
        {
            delete model_;
            model_ = nullptr;
        }

        const uint16_t textureEnd = SRL::VDP1::GetTextureCount();
        // The NYA loader allocates fresh CRAM banks for its paletted textures.
        // Duplicate palette IDs are harmless here: setting a bank free is idempotent.
        for (uint16_t slot = textureBase_; slot < textureEnd; ++slot)
        {
            const auto& meta = SRL::VDP1::Metadata[slot];
            if (meta.ColorMode != SRL::CRAM::TextureColorMode::RGB555)
                SRL::CRAM::SetBankUsedState(meta.PaletteId, meta.ColorMode, false);
        }
        SRL::VDP1::ResetTextureHeap(textureBase_);
        textureBase_ = SRL::VDP1::GetTextureCount();
        ownsTextures_ = false;
    }

    bool Available() const { return model_ != nullptr; }

    void Render(uint32_t tick)
    {
        if (!model_) return;

        // One revolution per ~20 seconds at 60 VBlanks/s, independent of FPS.
        const uint32_t phase = (tick - startTick_) % 1200u;
        const Angle yaw = Angle::BuildRaw(static_cast<uint16_t>((phase * 65536u) / 1200u));
        // SGL clips before drawing at 1/8 of the perspective screen distance
        // (slZdspLevel(3), configured by SRL::Core). At 45 degrees, Z=34 falls
        // behind that near plane; Z=80 leaves the whole scaled car in front.
        // Keep it in the right-hand side of the selection screen.
        const Vector3D position(Fxp::BuildRaw(17 << 16), Fxp::BuildRaw(0),
                                Fxp::BuildRaw(80 << 16));

        // Fixed menu camera facing +Z. This avoids depending on a LookAt matrix
        // left over from another menu frame; only this preview uses this view.
        SRL::Scene3D::SetDepthDisplayLevel(3);
        SRL::Scene3D::LoadIdentity();
        SRL::Math::Types::Vector2D projected{};
        const Fxp depth = SRL::Scene3D::ProjectToScreen(position, &projected);
        SRL::Debug::Print(3, 21, "PV m:%u f:%u t:%u s:%d x:%d z:%ld",
                          static_cast<unsigned>(model_->GetMeshCount()),
                          static_cast<unsigned>(model_->GetFaceCount()),
                          static_cast<unsigned>(SRL::VDP1::GetTextureCount() - textureBase_),
                          static_cast<int>(scale_.RawValue()),
                          static_cast<int>(projected.X.As<int16_t>()),
                          static_cast<long>(depth.RawValue()));
        SRL::Scene3D::PushMatrix();
        SRL::Scene3D::Translate(position);
        SRL::Scene3D::RotateY(yaw);
        SRL::Scene3D::Scale(scale_);
        SRL::Scene3D::Translate(-center_);
        for (size_t mesh = 0; mesh < model_->GetMeshCount(); ++mesh)
            model_->DrawAsFlat(mesh);
        SRL::Scene3D::PopMatrix();
    }

private:
    void ComputePlacement()
    {
        Vector3D minV(32767, 32767, 32767);
        Vector3D maxV(-32768, -32768, -32768);
        bool found = false;
        for (size_t i = 0; i < model_->GetMeshCount(); ++i)
        {
            const Vector3D* vertices = nullptr;
            size_t count = 0u;
            if (model_->IsSmooth())
            {
                const auto* mesh = model_->GetMesh<SRL::Types::SmoothMesh>(i);
                vertices = mesh->Vertices;
                count = mesh->VertexCount;
            }
            else
            {
                const auto* mesh = model_->GetMesh<SRL::Types::Mesh>(i);
                vertices = mesh->Vertices;
                count = mesh->VertexCount;
            }
            for (size_t v = 0; v < count; ++v)
            {
                const Vector3D& p = vertices[v];
                minV.X = SRL::Math::Min(minV.X, p.X);
                minV.Y = SRL::Math::Min(minV.Y, p.Y);
                minV.Z = SRL::Math::Min(minV.Z, p.Z);
                maxV.X = SRL::Math::Max(maxV.X, p.X);
                maxV.Y = SRL::Math::Max(maxV.Y, p.Y);
                maxV.Z = SRL::Math::Max(maxV.Z, p.Z);
                found = true;
            }
        }
        if (!found) return;

        center_ = Vector3D((minV.X + maxV.X) / 2,
                           (minV.Y + maxV.Y) / 2,
                           (minV.Z + maxV.Z) / 2);
        const Fxp width = maxV.X - minV.X;
        const Fxp height = maxV.Y - minV.Y;
        const Fxp length = maxV.Z - minV.Z;
        Fxp extent = SRL::Math::Max(width, length);
        extent = SRL::Math::Max(extent, height);
        if (extent > Fxp::BuildRaw(0))
            // Double the apparent size without moving the model behind SGL's
            // near clipping plane (halving Z=80 would hide it again).
            scale_ = Fxp::BuildRaw(28 << 16) / extent;
    }

    ModelObject* model_ = nullptr;
    bool ownsTextures_ = false;
    uint16_t textureBase_ = 0u;
    uint32_t startTick_ = 0u;
    Vector3D center_{Fxp::BuildRaw(0), Fxp::BuildRaw(0), Fxp::BuildRaw(0)};
    Fxp scale_ = Fxp::BuildRaw(1 << 16);
};
} // namespace GameMenu
