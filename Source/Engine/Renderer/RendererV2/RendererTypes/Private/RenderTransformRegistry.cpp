// Copyright (c) Wojciech Figat. All rights reserved.
#include "../RenderTransformRegistry.h"
#include "../../Proxys/IRenderPipelineWorldTransform.h"
#include "Engine/Graphics/GPUBuffer.h"
#include "Engine/Graphics/GPUContext.h"
#include "Engine/Graphics/GPUDevice.h"
#include "Engine/Core/Utilities.h"
#include <cmath>

RenderTransformRegistry::RenderTransformRegistry() { Slots.AddOne(); }
RenderTransformRegistry::~RenderTransformRegistry()
{
    for (auto& slot : Slots)
        if (slot.World) Delete(slot.World);
    SAFE_DELETE_GPU_RESOURCE(Buffer);
}
bool RenderTransformRegistry::IsValid(RenderTransformID id) const
{
    return id.Generation == 1 && id.Index > 0 && id.Index < static_cast<uint32>(Slots.Count()) && Slots[id.Index].World;
}
RenderTransformID RenderTransformRegistry::Register(const IRenderPipelineWorldTransform& world)
{
    auto* copy = world.Clone();
    if (!copy) return {};
    // Slots are deliberately never recycled, including while asynchronous GPU work may reference them.
    RenderTransformID id;
    id.Index = Slots.Count();
    id.Generation = 1;
    Slots.AddOne().World = copy;
    LiveCount++;
    return id;
}
bool RenderTransformRegistry::Update(RenderTransformID id, const IRenderPipelineWorldTransform& world)
{
    if (!IsValid(id)) return false;
    auto& slot = Slots[id.Index];
    if (slot.World->CopyFrom(world)) return true;
    auto* replacement = world.Clone();
    if (!replacement) return false;
    Delete(slot.World);
    slot.World = replacement;
    return true;
}
void RenderTransformRegistry::Dirty(uint32 index)
{
    DirtyFirst = Math::Min(DirtyFirst, static_cast<int32>(index));
    DirtyEnd = Math::Max(DirtyEnd, static_cast<int32>(index + 1));
}
bool RenderTransformRegistry::Release(RenderTransformID id)
{
    if (!IsValid(id)) return false;
    Delete(Slots[id.Index].World);
    Slots[id.Index].World = nullptr;
    LiveCount--;
    if (id.Index < Capacity)
        for (int32 range = 0; range < Ranges.Count(); range++)
        {
            const uint32 index = range * Capacity + id.Index;
            Records[index].Valid = 0;
            Dirty(index);
        }
    return true;
}
bool RenderTransformRegistry::ResizeStorage()
{
    const uint32 next = Math::Max(Capacity, static_cast<uint32>(Math::AlignUp(Slots.Count(), 32)));
    const uint64 count = static_cast<uint64>(next) * Ranges.Count();
    if (count > MAX_int32 / sizeof(RenderTransformGPUData)) return false;
    if (next == Capacity && count == Records.Count()) return true;
    Array<RenderTransformGPUData> resized;
    resized.Resize(static_cast<int32>(count));
    for (int32 range = 0; range < Ranges.Count(); range++)
        for (uint32 slot = 0; slot < Capacity; slot++)
        {
            const uint32 oldIndex = range * Capacity + slot;
            if (oldIndex < static_cast<uint32>(Records.Count()))
                resized[range * next + slot] = Records[oldIndex];
        }
    Records = MoveTemp(resized);
    Capacity = next;
    DirtyFirst = 0;
    DirtyEnd = Records.Count();
    return true;
}
bool RenderTransformRegistry::Flush(GPUContext* context)
{
    LastUploadCount = 0;
    if (!context || Records.IsEmpty()) return false;
    const uint32 size = Records.Count() * sizeof(RenderTransformGPUData);
    if (!Buffer) Buffer = GPUDevice::Instance->CreateBuffer(TEXT("Render Pipeline Transforms"));
    if (Buffer->GetSize() < size)
    {
        if (Buffer->Init(GPUBufferDescription::Structured(Records.Count(), sizeof(RenderTransformGPUData)))) return false;
        DirtyFirst = 0;
        DirtyEnd = Records.Count();
    }
    if (DirtyEnd > DirtyFirst)
    {
        context->UpdateBuffer(Buffer, Records.Get() + DirtyFirst,
            (DirtyEnd - DirtyFirst) * sizeof(RenderTransformGPUData), DirtyFirst * sizeof(RenderTransformGPUData));
        LastUploadCount = DirtyEnd - DirtyFirst;
        DirtyFirst = MAX_int32;
        DirtyEnd = 0;
    }
    return true;
}
bool RenderTransformRegistry::Prepare(const Guid& stage, const Guid& task, int32 view,
    const IRenderPipelineWorldTransform* origin, GPUContext* context, uint32& base)
{
    int32 range = -1;
    int32 free = -1;
    for (int32 i = 0; i < Ranges.Count(); i++)
    {
        const auto& item = Ranges[i];
        if (item.Active && item.Stage == stage && item.Task == task && item.ViewIndex == view) { range = i; break; }
        if (!item.Active) free = i;
    }
    if (range < 0)
    {
        range = free >= 0 ? free : Ranges.Count();
        if (range == Ranges.Count()) Ranges.AddOne();
        auto& item = Ranges[range];
        item.Stage = stage; item.Task = task; item.ViewIndex = view; item.Active = true;
    }
    if (!ResizeStorage()) return false;
    base = range * Capacity;
    for (int32 i = 0; i < Slots.Count(); i++)
    {
        RenderTransformGPUData record;
        auto* world = Slots[i].World;
        if (world)
        {
            auto* relative = origin ? world->RelativeTo(*origin) : world->Clone();
            record.Generation = 1;
            if (relative)
            {
                record.Valid = relative->TryGetMatrix(record.LocalToWorld) ? 1 : 0;
                Delete(relative);
            }
            for (float value : record.LocalToWorld.Raw)
                if (!std::isfinite(value)) record.Valid = 0;
        }
        auto& previous = Records[base + i];
        if (Platform::MemoryCompare(&previous, &record, sizeof(record)) != 0)
        {
            previous = record;
            Dirty(base + i);
        }
    }
    return Flush(context);
}
bool RenderTransformRegistry::GetMatrix(RenderTransformID id, uint32 base, Matrix& result) const
{
    if (!IsValid(id) || Capacity == 0 || base % Capacity != 0 || base / Capacity >= static_cast<uint32>(Ranges.Count())
        || !Ranges[base / Capacity].Active || base + id.Index >= static_cast<uint32>(Records.Count())) return false;
    const auto& record = Records[base + id.Index];
    if (!record.Valid || record.Generation != id.Generation) return false;
    result = record.LocalToWorld;
    return true;
}
void RenderTransformRegistry::ReleaseStage(const Guid& stage)
{
    for (int32 i = 0; i < Ranges.Count(); i++)
        if (Ranges[i].Active && Ranges[i].Stage == stage)
        {
            Ranges[i].Active = false;
            for (uint32 slot = 0; slot < Capacity; slot++) { Records[i * Capacity + slot].Valid = 0; Dirty(i * Capacity + slot); }
        }
}
void RenderTransformRegistry::ReleaseTask(const Guid& task)
{
    for (int32 i = 0; i < Ranges.Count(); i++)
        if (Ranges[i].Active && Ranges[i].Task == task)
        {
            Ranges[i].Active = false;
            for (uint32 slot = 0; slot < Capacity; slot++) { Records[i * Capacity + slot].Valid = 0; Dirty(i * Capacity + slot); }
        }
}
