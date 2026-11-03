param(
    [string]$DataDir = "C:\saturn\SaturnRingLib-main\Projects\pacote_rancing",
    [string]$OutDir = "C:\saturn\SaturnRingLib-main\Projects\pacote_rancing",
    [int]$Lod = 8,
    [int]$SegmentId = 0,
    # "" high mesh; "L" mid mesh; "D" distant mesh with independent faces.
    [string]$AssetTag = "",
    [switch]$AllSegments = $false,
    [switch]$CanonicalizeQuadUvOrder = $false,
    [int]$QuadUvEdgeTolerance = 192,
    [int]$QuadUvHighTolerance = 704,
    [switch]$CanonicalizeHighToleranceAllFamilies = $true,
    [string]$SegmentsMapPath = "",
    [string]$OrientationReportPath = "",
    [string[]]$CanonicalizeExcludeSourceStems = @(),
    [string[]]$CanonicalizeHighToleranceSourceStems = @("f02164", "f01764", "f04764", "f00764", "f00964", "f03764", "f00864", "f03464")
)

Set-StrictMode -Version Latest
$ErrorActionPreference = "Stop"

$script:canonicalizeExcludeFamilyId = @{}
$script:canonicalizeHighToleranceFamilyId = @{}
$script:manualOrientationFixBySegmentFamily = @{}
$script:surfaceTypeByFamilyId = @{}
$script:orientationReportEntries = New-Object System.Collections.Generic.List[object]

$script:SurfaceTypeUnknown = [byte]0
$script:SurfaceTypeAsphalt = [byte]1
$script:SurfaceTypeEscape = [byte]2
$script:SurfaceTypeGrass = [byte]3

$script:FaceSurfaceFlagGround = [uint16]0x0001
$script:FaceSurfaceFlagWall = [uint16]0x0002
$script:FaceSurfaceFlagDriveable = [uint16]0x0004
$script:FaceSurfaceFlagWettable = [uint16]0x0008

function Normalize-SourceStem([string]$Stem) {
    if ([string]::IsNullOrWhiteSpace($Stem)) { return "" }
    return ([regex]::Replace($Stem.Trim().ToLowerInvariant(), '[^a-z0-9]+', ''))
}

function Build-CanonicalizeExcludeFamilyIdMap(
    [string]$MapPath,
    [string[]]$ExcludeStems
) {
    $out = @{}
    if ([string]::IsNullOrWhiteSpace($MapPath)) { return $out }
    if (-not (Test-Path -LiteralPath $MapPath)) { return $out }

    $exclude = New-Object 'System.Collections.Generic.HashSet[string]'
    foreach ($rawStem in @($ExcludeStems)) {
        $stem = Normalize-SourceStem ([string]$rawStem)
        if ([string]::IsNullOrWhiteSpace($stem)) { continue }
        [void]$exclude.Add($stem)
    }
    try {
        $json = Get-Content -LiteralPath $MapPath -Raw | ConvertFrom-Json
        foreach ($family in @($json.textureFamilies)) {
            if ($null -eq $family) { continue }
            if (-not ($family.PSObject.Properties.Name -contains "id")) { continue }
            # uvUnwrap already bakes the OBJ corner order into the derived
            # bitmap. Rotating vertices again would rotate the bitmap a second
            # time and break continuity across the shared Blender UV island.
            if ($family.PSObject.Properties.Name -contains "uvUnwrap" -and $null -ne $family.uvUnwrap) {
                $out[[uint32]$family.id] = $true
                continue
            }
            if (-not ($family.PSObject.Properties.Name -contains "sourceStem")) { continue }
            $stem = Normalize-SourceStem ([string]$family.sourceStem)
            if ([string]::IsNullOrWhiteSpace($stem)) { continue }
            if (-not $exclude.Contains($stem)) { continue }
            $out[[uint32]$family.id] = $true
        }
    }
    catch {
        return @{}
    }

    return $out
}

function Build-CanonicalizeFamilyIdMapBySourceStems(
    [string]$MapPath,
    [string[]]$SourceStems
) {
    $out = @{}
    if ([string]::IsNullOrWhiteSpace($MapPath)) { return $out }
    if (-not (Test-Path -LiteralPath $MapPath)) { return $out }

    $targetStems = New-Object 'System.Collections.Generic.HashSet[string]'
    foreach ($rawStem in @($SourceStems)) {
        $stem = Normalize-SourceStem ([string]$rawStem)
        if ([string]::IsNullOrWhiteSpace($stem)) { continue }
        [void]$targetStems.Add($stem)
    }
    if ($targetStems.Count -eq 0) { return $out }

    try {
        $json = Get-Content -LiteralPath $MapPath -Raw | ConvertFrom-Json
        foreach ($family in @($json.textureFamilies)) {
            if ($null -eq $family) { continue }
            if (-not ($family.PSObject.Properties.Name -contains "id")) { continue }
            if (-not ($family.PSObject.Properties.Name -contains "sourceStem")) { continue }
            $stem = Normalize-SourceStem ([string]$family.sourceStem)
            if ([string]::IsNullOrWhiteSpace($stem)) { continue }
            if (-not $targetStems.Contains($stem)) { continue }
            $out[[uint32]$family.id] = $true
        }
    }
    catch {
        return @{}
    }

    return $out
}

function Build-FamilyIdBySourceStemMap(
    [string]$MapPath
) {
    $out = @{}
    if ([string]::IsNullOrWhiteSpace($MapPath)) { return $out }
    if (-not (Test-Path -LiteralPath $MapPath)) { return $out }

    try {
        $json = Get-Content -LiteralPath $MapPath -Raw | ConvertFrom-Json
        foreach ($family in @($json.textureFamilies)) {
            if ($null -eq $family) { continue }
            if (-not ($family.PSObject.Properties.Name -contains "id")) { continue }
            if (-not ($family.PSObject.Properties.Name -contains "sourceStem")) { continue }
            $stem = Normalize-SourceStem ([string]$family.sourceStem)
            if ([string]::IsNullOrWhiteSpace($stem)) { continue }
            $out[$stem] = [uint32]$family.id
        }
    }
    catch {
        return @{}
    }

    return $out
}

function Build-SurfaceTypeByFamilyIdMap(
    [string]$MapPath
) {
    $out = @{}
    if ([string]::IsNullOrWhiteSpace($MapPath)) { return $out }
    if (-not (Test-Path -LiteralPath $MapPath)) { return $out }

    $asphaltStems = New-Object 'System.Collections.Generic.HashSet[string]'
    # Keep this fallback catalog synchronized with build_all. Normal builds
    # consume the explicit value annotated in segments_map, but standalone SDR
    # generation must classify the current asphalt sources identically.
    foreach ($stem in @("f01064", "f04664", "f04764", "f05964", "f06064", "f06164", "f06264", "f06364", "f07564", "f07664", "f07764")) {
        [void]$asphaltStems.Add($stem)
    }
    $escapeStems = New-Object 'System.Collections.Generic.HashSet[string]'
    foreach ($stem in @("f01864", "f00164", "f00264", "f00364", "f00464", "f00564")) {
        [void]$escapeStems.Add($stem)
    }
    $grassStems = New-Object 'System.Collections.Generic.HashSet[string]'
    foreach ($stem in @("f06864", "f04364", "f02564", "f02464", "f02364")) {
        [void]$grassStems.Add($stem)
    }

    try {
        $json = Get-Content -LiteralPath $MapPath -Raw | ConvertFrom-Json
        foreach ($family in @($json.textureFamilies)) {
            if ($null -eq $family) { continue }
            if (-not ($family.PSObject.Properties.Name -contains "id")) { continue }

            $surfaceType = $script:SurfaceTypeUnknown
            # Prefer explicit classification from segments_map when available.
            if ($family.PSObject.Properties.Name -contains "surfaceTypeId") {
                $explicitId = [int]$family.surfaceTypeId
                if ($explicitId -ge 0 -and $explicitId -le 255) {
                    $surfaceType = [byte]$explicitId
                }
            }
            elseif ($family.PSObject.Properties.Name -contains "surfaceType") {
                $explicitName = ([string]$family.surfaceType).Trim().ToLowerInvariant()
                switch ($explicitName) {
                    "asphalt" { $surfaceType = $script:SurfaceTypeAsphalt }
                    "asfalto" { $surfaceType = $script:SurfaceTypeAsphalt }
                    "escape" { $surfaceType = $script:SurfaceTypeEscape }
                    "escapearea" { $surfaceType = $script:SurfaceTypeEscape }
                    "escape_area" { $surfaceType = $script:SurfaceTypeEscape }
                    "grass" { $surfaceType = $script:SurfaceTypeGrass }
                    "grama" { $surfaceType = $script:SurfaceTypeGrass }
                }
            }

            $stem = ""
            if ($family.PSObject.Properties.Name -contains "sourceStem") {
                $stem = Normalize-SourceStem ([string]$family.sourceStem)
            }
            if ([string]::IsNullOrWhiteSpace($stem) -and
                $family.PSObject.Properties.Name -contains "variants" -and
                $family.variants -and
                $family.variants.PSObject.Properties.Name -contains "64") {
                $stem = Normalize-SourceStem ([string]$family.variants."64")
            }
            if ([string]::IsNullOrWhiteSpace($stem) -and
                $family.PSObject.Properties.Name -contains "imageFiles" -and
                $family.imageFiles -and
                $family.imageFiles.PSObject.Properties.Name -contains "64") {
                $stem = Normalize-SourceStem ([string]$family.imageFiles."64")
            }

            if ($surfaceType -eq $script:SurfaceTypeUnknown -and -not [string]::IsNullOrWhiteSpace($stem)) {
                if ($asphaltStems.Contains($stem)) {
                    $surfaceType = $script:SurfaceTypeAsphalt
                }
                elseif ($escapeStems.Contains($stem)) {
                    $surfaceType = $script:SurfaceTypeEscape
                }
                elseif ($grassStems.Contains($stem)) {
                    $surfaceType = $script:SurfaceTypeGrass
                }
            }
            $out[[uint32]$family.id] = [byte]$surfaceType
        }
    }
    catch {
        return @{}
    }

    return $out
}

function Add-ManualOrientationRule(
    [hashtable]$Dst,
    [hashtable]$FamilyByStem,
    [int]$StartSeg,
    [int]$EndSeg,
    [string[]]$Stems,
    [string]$Op
) {
    if ($StartSeg -gt $EndSeg) { return }
    for ($sid = $StartSeg; $sid -le $EndSeg; $sid++) {
        if (-not $Dst.ContainsKey($sid)) {
            $Dst[$sid] = @{}
        }
        foreach ($rawStem in @($Stems)) {
            $stem = Normalize-SourceStem $rawStem
            if ([string]::IsNullOrWhiteSpace($stem)) { continue }
            if (-not $FamilyByStem.ContainsKey($stem)) { continue }
            $fid = [uint32]$FamilyByStem[$stem]
            $Dst[$sid][$fid] = $Op
        }
    }
}

function Build-ManualOrientationFixMap(
    [string]$MapPath
) {
    $out = @{}
    $familyByStem = Build-FamilyIdBySourceStemMap -MapPath $MapPath
    if ($familyByStem.Count -eq 0) { return $out }

    # Casos reportados em 2026-04-03:
    # "girada" -> rot90
    # "de cabeça para baixo" -> rot180
    Add-ManualOrientationRule -Dst $out -FamilyByStem $familyByStem -StartSeg 44  -EndSeg 44  -Stems @("f03164") -Op "rot90"
    Add-ManualOrientationRule -Dst $out -FamilyByStem $familyByStem -StartSeg 53  -EndSeg 53  -Stems @("f02764") -Op "rot90"
    Add-ManualOrientationRule -Dst $out -FamilyByStem $familyByStem -StartSeg 54  -EndSeg 54  -Stems @("f00664") -Op "rot90"

    # Segment 63 contains two independently unwrapped F05464 quads. Their OBJ
    # corner order already carries the Blender orientation; the generic +U edge
    # heuristic rotates one of them by 90 degrees.
    Add-ManualOrientationRule -Dst $out -FamilyByStem $familyByStem -StartSeg 63  -EndSeg 63  -Stems @("f05464") -Op "preserve"

    Add-ManualOrientationRule -Dst $out -FamilyByStem $familyByStem -StartSeg 56  -EndSeg 97  -Stems @("f00864") -Op "rot180"
    Add-ManualOrientationRule -Dst $out -FamilyByStem $familyByStem -StartSeg 78  -EndSeg 78  -Stems @("f00764") -Op "rot180"
    Add-ManualOrientationRule -Dst $out -FamilyByStem $familyByStem -StartSeg 81  -EndSeg 81  -Stems @("f00764") -Op "rot180"
    Add-ManualOrientationRule -Dst $out -FamilyByStem $familyByStem -StartSeg 102 -EndSeg 102 -Stems @("f00764") -Op "rot180"
    Add-ManualOrientationRule -Dst $out -FamilyByStem $familyByStem -StartSeg 112 -EndSeg 112 -Stems @("f03164") -Op "rot180"
    Add-ManualOrientationRule -Dst $out -FamilyByStem $familyByStem -StartSeg 120 -EndSeg 120 -Stems @("f00664") -Op "rot180"
    Add-ManualOrientationRule -Dst $out -FamilyByStem $familyByStem -StartSeg 127 -EndSeg 127 -Stems @("f02764") -Op "rot180"
    Add-ManualOrientationRule -Dst $out -FamilyByStem $familyByStem -StartSeg 129 -EndSeg 129 -Stems @("f00664", "f00764") -Op "rot180"
    Add-ManualOrientationRule -Dst $out -FamilyByStem $familyByStem -StartSeg 270 -EndSeg 305 -Stems @("f00864") -Op "rot180"

    return $out
}

function Read-U16([byte[]]$Bytes, [int]$Offset) {
    return [uint16][System.BitConverter]::ToUInt16($Bytes, $Offset)
}

function Read-U32([byte[]]$Bytes, [int]$Offset) {
    return [uint32][System.BitConverter]::ToUInt32($Bytes, $Offset)
}

function Read-I16([byte[]]$Bytes, [int]$Offset) {
    return [int16][System.BitConverter]::ToInt16($Bytes, $Offset)
}

function Read-I32([byte[]]$Bytes, [int]$Offset) {
    return [int32][System.BitConverter]::ToInt32($Bytes, $Offset)
}

function Write-U16([System.IO.BinaryWriter]$Bw, [uint16]$Value) {
    $Bw.Write($Value)
}

function Write-U32([System.IO.BinaryWriter]$Bw, [uint32]$Value) {
    $Bw.Write($Value)
}

function Write-I32([System.IO.BinaryWriter]$Bw, [int32]$Value) {
    $Bw.Write($Value)
}

function Align-4([uint32]$Value) {
    return [uint32](($Value + 3) -band (-bnot 3))
}

function Resolve-SegmentList([string]$BaseDir, [int]$SingleId, [bool]$UseAll, [string]$Tag = "") {
    if ($UseAll) {
        $ids = New-Object System.Collections.Generic.List[int]
        $filter = if ($Tag -eq "") { "S???.GEO" } else { "S???$Tag.GEO" }
        $geoFiles = @(Get-ChildItem -LiteralPath $BaseDir -File -Filter $filter -ErrorAction SilentlyContinue | Sort-Object Name)
        foreach ($file in $geoFiles) {
            if ($Tag -ne "") {
                if ($file.BaseName -match ('^S(\d{3})' + $Tag + '$')) {
                    $ids.Add([int]$Matches[1]) | Out-Null
                }
            }
            else {
                # Exclude S001L when packing high
                if ($file.BaseName -match '^S(\d{3})$') {
                    $ids.Add([int]$Matches[1]) | Out-Null
                }
            }
        }
        return @($ids.ToArray())
    }

    if ($SingleId -le 0) {
        throw "Informe -SegmentId ou use -AllSegments."
    }

    return @($SingleId)
}

function Load-Geo([string]$Path) {
    if (-not (Test-Path -LiteralPath $Path)) {
        throw "GEO nao encontrado: $Path"
    }

    [byte[]]$bytes = [System.IO.File]::ReadAllBytes($Path)
    if ($bytes.Length -lt 24) {
        throw "GEO pequeno demais: $Path"
    }

    $magic = Read-U32 $bytes 0
    $version = Read-U16 $bytes 4
    if ($magic -ne 0x314F4547) { throw "Magic GEO invalido em $Path" }
    if ($version -ne 1) { throw "Versao GEO invalida em $Path" }

    $segmentId = [int](Read-U32 $bytes 8)
    $payloadBytes = [int](Read-U32 $bytes 12)
    if (($payloadBytes + 16) -gt $bytes.Length) {
        throw "Payload GEO invalido em $Path"
    }

    $vertexCount = [int](Read-U32 $bytes 16)
    $faceCount = [int](Read-U32 $bytes 20)
    $vertexOffset = 24
    $faceOffset = $vertexOffset + ($vertexCount * 12)
    $needBytes = $faceOffset + ($faceCount * 28)
    if ($needBytes -gt $bytes.Length) {
        throw "Tabela GEO truncada em $Path"
    }

    $verts = New-Object System.Collections.Generic.List[object]
    for ($i = 0; $i -lt $vertexCount; $i++) {
        $off = $vertexOffset + ($i * 12)
        $verts.Add([pscustomobject]@{
            x = [int32](Read-I32 $bytes ($off + 0))
            y = [int32](Read-I32 $bytes ($off + 4))
            z = [int32](Read-I32 $bytes ($off + 8))
        }) | Out-Null
    }

    $faces = New-Object System.Collections.Generic.List[object]
    for ($i = 0; $i -lt $faceCount; $i++) {
        $off = $faceOffset + ($i * 28)
        $face = [pscustomobject]@{
            vertex = @(
                [uint16](Read-U16 $bytes ($off + 0)),
                [uint16](Read-U16 $bytes ($off + 2)),
                [uint16](Read-U16 $bytes ($off + 4)),
                [uint16](Read-U16 $bytes ($off + 6))
            )
            u = @(
                [int16](Read-I16 $bytes ($off + 8)),
                [int16](Read-I16 $bytes ($off + 10)),
                [int16](Read-I16 $bytes ($off + 12)),
                [int16](Read-I16 $bytes ($off + 14))
            )
            v = @(
                [int16](Read-I16 $bytes ($off + 16)),
                [int16](Read-I16 $bytes ($off + 18)),
                [int16](Read-I16 $bytes ($off + 20)),
                [int16](Read-I16 $bytes ($off + 22))
            )
            kind = [byte]$bytes[$off + 24]
        }
        $faces.Add($face) | Out-Null
    }

    return [pscustomobject]@{
        segmentId = $segmentId
        vertexCount = $vertexCount
        faceCount = $faceCount
        verts = $verts
        faces = $faces
    }
}

function Load-Mat([string]$Path) {
    if (-not (Test-Path -LiteralPath $Path)) {
        throw "MAT nao encontrado: $Path"
    }

    [byte[]]$bytes = [System.IO.File]::ReadAllBytes($Path)
    if ($bytes.Length -lt 20) {
        throw "MAT pequeno demais: $Path"
    }

    $magic = Read-U32 $bytes 0
    $version = Read-U16 $bytes 4
    if ($magic -ne 0x3154414D) { throw "Magic MAT invalido em $Path" }
    if ($version -ne 1) { throw "Versao MAT invalida em $Path" }

    $segmentId = [int](Read-U32 $bytes 8)
    $payloadBytes = [int](Read-U32 $bytes 12)
    if (($payloadBytes + 16) -gt $bytes.Length) {
        throw "Payload MAT invalido em $Path"
    }

    $faceCount = [int](Read-U32 $bytes 16)
    $bindingOffset = 20
    $needBytes = $bindingOffset + ($faceCount * 4)
    if ($needBytes -gt $bytes.Length) {
        throw "Tabela MAT truncada em $Path"
    }

    $families = New-Object System.Collections.Generic.List[uint32]
    for ($i = 0; $i -lt $faceCount; $i++) {
        $off = $bindingOffset + ($i * 4)
        $families.Add([uint32](Read-U32 $bytes $off)) | Out-Null
    }

    return [pscustomobject]@{
        segmentId = $segmentId
        faceCount = $faceCount
        families = $families
    }
}

function Reorder-QuadVerticesFromUv([object]$Face, [int]$EdgeTolerance) {
    $result = @([uint16]$Face.vertex[0], [uint16]$Face.vertex[1], [uint16]$Face.vertex[2], [uint16]$Face.vertex[3])

    $minU = [int]$Face.u[0]
    $maxU = [int]$Face.u[0]
    $minV = [int]$Face.v[0]
    $maxV = [int]$Face.v[0]
    for ($i = 1; $i -lt 4; $i++) {
        $minU = [Math]::Min($minU, [int]$Face.u[$i])
        $maxU = [Math]::Max($maxU, [int]$Face.u[$i])
        $minV = [Math]::Min($minV, [int]$Face.v[$i])
        $maxV = [Math]::Max($maxV, [int]$Face.v[$i])
    }

    if ($minU -eq $maxU -or $minV -eq $maxV) {
        return ,$result
    }

    # The draw-ready format does not keep per-corner UVs: the VDP1 textured quad
    # maps its horizontal texture axis onto the first polygon edge. Choose the
    # cyclic OBJ edge whose UV direction is most closely aligned with +U.
    # This preserves an already-correct TL->TR edge (for example F02664) while
    # still recovering rotated/tiled islands such as F05464. Min/max corner
    # selection is not sufficient because choosing BL instead of TL rotates the
    # full texture by 90 degrees. Never mirror: that would reverse OBJ winding.
    [double]$rangeU = [Math]::Max(1.0, ([double]$maxU - [double]$minU))
    [double]$rangeV = [Math]::Max(1.0, ([double]$maxV - [double]$minV))
    [double]$bestAlignment = [double]::NegativeInfinity
    [int]$startCorner = 0
    for ($i = 0; $i -lt 4; $i++) {
        [int]$next = ($i + 1) % 4
        [double]$du = (([double][int]$Face.u[$next]) - ([double][int]$Face.u[$i])) / $rangeU
        [double]$dv = (([double][int]$Face.v[$next]) - ([double][int]$Face.v[$i])) / $rangeV
        [double]$length = [Math]::Sqrt(($du * $du) + ($dv * $dv))
        if ($length -le 0.000000001) {
            continue
        }

        [double]$alignment = $du / $length
        if ($alignment -gt $bestAlignment) {
            $bestAlignment = $alignment
            $startCorner = $i
        }
    }

    # Keep the parameter for CLI compatibility with existing build scripts.
    $null = $EdgeTolerance
    return @(
        [uint16]$Face.vertex[($startCorner + 0) % 4],
        [uint16]$Face.vertex[($startCorner + 1) % 4],
        [uint16]$Face.vertex[($startCorner + 2) % 4],
        [uint16]$Face.vertex[($startCorner + 3) % 4]
    )
}

function Build-FaceNormal([object[]]$Verts, [uint16[]]$Indices) {
    $ia = [int]$Indices[0]
    $ib = [int]$Indices[1]
    $ic = [int]$Indices[2]
    if ($ia -lt 0 -or $ib -lt 0 -or $ic -lt 0) {
        return @(0, 0, 0)
    }
    if ($ia -ge $Verts.Count -or $ib -ge $Verts.Count -or $ic -ge $Verts.Count) {
        return @(0, 0, 0)
    }

    $a = $Verts[$ia]
    $b = $Verts[$ib]
    $c = $Verts[$ic]

    $abx = [int64]$b.x - [int64]$a.x
    $aby = [int64]$b.y - [int64]$a.y
    $abz = [int64]$b.z - [int64]$a.z
    $acx = [int64]$c.x - [int64]$a.x
    $acy = [int64]$c.y - [int64]$a.y
    $acz = [int64]$c.z - [int64]$a.z

    $rawNx = [int64]((($aby * $acz) - ($abz * $acy)) -shr 16)
    $rawNy = [int64]((($abz * $acx) - ($abx * $acz)) -shr 16)
    $rawNz = [int64]((($abx * $acy) - ($aby * $acx)) -shr 16)

    if ($rawNx -lt [int64][int]::MinValue) { $rawNx = [int64][int]::MinValue }
    if ($rawNx -gt [int64][int]::MaxValue) { $rawNx = [int64][int]::MaxValue }
    if ($rawNy -lt [int64][int]::MinValue) { $rawNy = [int64][int]::MinValue }
    if ($rawNy -gt [int64][int]::MaxValue) { $rawNy = [int64][int]::MaxValue }
    if ($rawNz -lt [int64][int]::MinValue) { $rawNz = [int64][int]::MinValue }
    if ($rawNz -gt [int64][int]::MaxValue) { $rawNz = [int64][int]::MaxValue }

    $nx = [int32]$rawNx
    $ny = [int32]$rawNy
    $nz = [int32]$rawNz

    return @($nx, $ny, $nz)
}

function Get-SurfaceTypeForFamilyId([uint32]$FamilyId) {
    if ($script:surfaceTypeByFamilyId.ContainsKey($FamilyId)) {
        return [byte]$script:surfaceTypeByFamilyId[$FamilyId]
    }
    return [byte]$script:SurfaceTypeUnknown
}

function Build-FaceSurfaceFlags([int32]$NormalY, [byte]$SurfaceType) {
    # Normal.Y is 16.16 fixed-point. Use wide thresholds to classify ramps as ground.
    $absNy = [Math]::Abs([int64]$NormalY)
    [int64]$groundMin = 32768  # ~0.50
    [int64]$wallMax = 13107    # ~0.20

    [uint16]$flags = 0
    if ($absNy -ge $groundMin) {
        $flags = [uint16]($flags -bor $script:FaceSurfaceFlagGround)
    }
    elseif ($absNy -le $wallMax) {
        $flags = [uint16]($flags -bor $script:FaceSurfaceFlagWall)
    }

    $isDriveSurface =
        ($SurfaceType -eq $script:SurfaceTypeAsphalt) -or
        ($SurfaceType -eq $script:SurfaceTypeEscape) -or
        ($SurfaceType -eq $script:SurfaceTypeGrass)
    if ($isDriveSurface) {
        $flags = [uint16]($flags -bor $script:FaceSurfaceFlagDriveable)
        $flags = [uint16]($flags -bor $script:FaceSurfaceFlagWettable)
    }
    else {
        # Regra POC: toda face com textura fora da lista de solo é parede.
        $flags = [uint16]($flags -bor $script:FaceSurfaceFlagWall)
    }

    return $flags
}

function Build-BaseColor([uint32]$FamilyId) {
    $m = [uint16]($FamilyId -band 0x1F)
    if ($m -eq 0) { $m = 0x1F }
    return [uint16](0x8400 -bor $m)
}

function Apply-QuadOrientationOp([uint16[]]$Indices, [string]$Op) {
    if ($null -eq $Indices -or $Indices.Count -lt 4) {
        return $Indices
    }
    switch ($Op) {
        "rot90" {
            return @(
                [uint16]$Indices[1],
                [uint16]$Indices[2],
                [uint16]$Indices[3],
                [uint16]$Indices[0]
            )
        }
        "rot180" {
            return @(
                [uint16]$Indices[2],
                [uint16]$Indices[3],
                [uint16]$Indices[0],
                [uint16]$Indices[1]
            )
        }
        "rot270" {
            return @(
                [uint16]$Indices[3],
                [uint16]$Indices[0],
                [uint16]$Indices[1],
                [uint16]$Indices[2]
            )
        }
        default {
            return $Indices
        }
    }
}

function Write-Sdr([int]$Id, [object]$Geo, [object]$Mat, [string]$TargetPath) {
    if ($Geo.segmentId -ne $Mat.segmentId) {
        throw ("SegmentId divergente GEO/MAT no segmento {0}" -f $Id)
    }
    if ($Geo.faceCount -ne $Mat.faceCount) {
        throw ("FaceCount divergente GEO/MAT no segmento {0}" -f $Id)
    }

    $vertexCount = [uint32]$Geo.vertexCount
    $faceCount = [uint32]$Geo.faceCount

    $minX = [int32]0x7FFFFFFF
    $minY = [int32]0x7FFFFFFF
    $minZ = [int32]0x7FFFFFFF
    $maxX = [int32]([int]0x80000000)
    $maxY = [int32]([int]0x80000000)
    $maxZ = [int32]([int]0x80000000)

    foreach ($v in $Geo.verts) {
        $minX = [Math]::Min($minX, [int32]$v.x)
        $minY = [Math]::Min($minY, [int32]$v.y)
        $minZ = [Math]::Min($minZ, [int32]$v.z)
        $maxX = [Math]::Max($maxX, [int32]$v.x)
        $maxY = [Math]::Max($maxY, [int32]$v.y)
        $maxZ = [Math]::Max($maxZ, [int32]$v.z)
    }

    $centerX = [int32](([int64]$minX + [int64]$maxX) / 2)
    $centerY = [int32](([int64]$minY + [int64]$maxY) / 2)
    $centerZ = [int32](([int64]$minZ + [int64]$maxZ) / 2)

    $headerSize = [uint32]80
    $verticesBytes = [uint32]($vertexCount * 12)
    $facesBytes = [uint32]($faceCount * 24)
    $attrsBytes = [uint32]($faceCount * 16)
    $familyBytes = [uint32]($faceCount * 2)

    $verticesOffset = Align-4 $headerSize
    $facesOffset = Align-4 ($verticesOffset + $verticesBytes)
    $attrsOffset = Align-4 ($facesOffset + $facesBytes)
    $familyOffset = Align-4 ($attrsOffset + $attrsBytes)

    $targetDir = Split-Path -Parent $TargetPath
    if (-not (Test-Path -LiteralPath $targetDir)) {
        New-Item -ItemType Directory -Force -Path $targetDir | Out-Null
    }

    $fs = [System.IO.File]::Open($TargetPath, [System.IO.FileMode]::Create, [System.IO.FileAccess]::Write, [System.IO.FileShare]::None)
    try {
        $bw = New-Object System.IO.BinaryWriter($fs)

        # HeaderV1
        Write-U32 $bw 0x31524453
        Write-U16 $bw 1
        Write-U16 $bw 80
        Write-U16 $bw ([uint16]$Id)
        Write-U16 $bw 0
        Write-U32 $bw $vertexCount
        Write-U32 $bw $faceCount
        Write-I32 $bw $centerX
        Write-I32 $bw $centerY
        Write-I32 $bw $centerZ
        Write-I32 $bw $minX
        Write-I32 $bw $minY
        Write-I32 $bw $minZ
        Write-I32 $bw $maxX
        Write-I32 $bw $maxY
        Write-I32 $bw $maxZ
        Write-U32 $bw $verticesOffset
        Write-U32 $bw $facesOffset
        Write-U32 $bw $attrsOffset
        Write-U32 $bw $familyOffset
        Write-U32 $bw 0
        Write-U32 $bw 0

        while ($fs.Position -lt $verticesOffset) { $bw.Write([byte]0) }

        # Vertex[]
        foreach ($v in $Geo.verts) {
            Write-I32 $bw ([int32]$v.x)
            Write-I32 $bw ([int32]$v.y)
            Write-I32 $bw ([int32]$v.z)
        }

        while ($fs.Position -lt $facesOffset) { $bw.Write([byte]0) }

        # Face[]
        for ($fi = 0; $fi -lt $Geo.faces.Count; $fi++) {
            $srcFace = $Geo.faces[$fi]
            $familyId = [uint32]$Mat.families[$fi]

            [uint16[]]$indices = @(
                [uint16]$srcFace.vertex[0],
                [uint16]$srcFace.vertex[1],
                [uint16]$srcFace.vertex[2],
                [uint16]$srcFace.vertex[3]
            )

            if ([int]$srcFace.kind -eq 4) {
                $manualOp = ""
                if ($script:manualOrientationFixBySegmentFamily.ContainsKey($Id)) {
                    $segFix = $script:manualOrientationFixBySegmentFamily[$Id]
                    if ($segFix -and $segFix.ContainsKey($familyId)) {
                        $manualOp = [string]$segFix[$familyId]
                    }
                }
                $allowCanonicalize = $CanonicalizeQuadUvOrder
                if ($manualOp -eq "preserve") { $allowCanonicalize = $false }
                if ($allowCanonicalize -and $script:canonicalizeExcludeFamilyId.ContainsKey($familyId)) {
                    $allowCanonicalize = $false
                }
                if ($allowCanonicalize) {
                    $effectiveTol = [int][Math]::Max(0, $QuadUvEdgeTolerance)
                    $useHighTol = $CanonicalizeHighToleranceAllFamilies
                    if (-not $useHighTol -and $script:canonicalizeHighToleranceFamilyId.ContainsKey($familyId)) {
                        $useHighTol = $true
                    }
                    if ($useHighTol) {
                        $effectiveTol = [int][Math]::Max($effectiveTol, [int][Math]::Max(0, $QuadUvHighTolerance))
                    }
                    $indices = [uint16[]](Reorder-QuadVerticesFromUv $srcFace $effectiveTol)
                }

                if (-not [string]::IsNullOrWhiteSpace($manualOp) -and $manualOp -ne "preserve") {
                    $indices = [uint16[]](Apply-QuadOrientationOp $indices $manualOp)
                }

                $rotation = -1
                for ($candidate = 0; $candidate -lt 4; $candidate++) {
                    $matches = $true
                    for ($corner = 0; $corner -lt 4; $corner++) {
                        if ([uint16]$indices[$corner] -ne [uint16]$srcFace.vertex[($candidate + $corner) % 4]) {
                            $matches = $false
                            break
                        }
                    }
                    if ($matches) { $rotation = $candidate * 90; break }
                }
                $script:orientationReportEntries.Add([pscustomobject]([ordered]@{
                    segmentId = [int]$Id
                    faceIndex = [int]$fi
                    familyId = [int]$familyId
                    assetTag = [string]$tag
                    uvU = @($srcFace.u | ForEach-Object { [int]$_ })
                    uvV = @($srcFace.v | ForEach-Object { [int]$_ })
                    sourceVertices = @($srcFace.vertex | ForEach-Object { [int]$_ })
                    outputVertices = @($indices | ForEach-Object { [int]$_ })
                    rotationDegrees = [int]$rotation
                    manualOperation = [string]$manualOp
                    windingPreserved = ($rotation -ge 0)
                })) | Out-Null
            } else {
                $indices[3] = $indices[2]
            }

            for ($i = 0; $i -lt 4; $i++) {
                if ([int]$indices[$i] -ge $Geo.verts.Count) {
                    throw ("Indice de vertice invalido no segmento {0} face {1}" -f $Id, $fi)
                }
            }

            $normal = Build-FaceNormal $Geo.verts $indices
            $surfaceType = Get-SurfaceTypeForFamilyId $familyId
            $surfaceFlags = Build-FaceSurfaceFlags ([int32]$normal[1]) $surfaceType

            Write-U16 $bw $indices[0]
            Write-U16 $bw $indices[1]
            Write-U16 $bw $indices[2]
            Write-U16 $bw $indices[3]
            Write-I32 $bw ([int32]$normal[0])
            Write-I32 $bw ([int32]$normal[1])
            Write-I32 $bw ([int32]$normal[2])
            $kindValue = if ([int]$srcFace.kind -eq 3) { [byte]3 } else { [byte]4 }
            $bw.Write($kindValue)
            $bw.Write([byte]$surfaceType)
            Write-U16 $bw $surfaceFlags
        }

        while ($fs.Position -lt $attrsOffset) { $bw.Write([byte]0) }

        # AttrBase[]
        for ($fi = 0; $fi -lt $Geo.faces.Count; $fi++) {
            $familyId = [uint32]$Mat.families[$fi]
            Write-U16 $bw 1 # VisibilityMode::DoubleSided
            Write-U16 $bw 0 # SortMode::Center
            Write-U16 $bw (Build-BaseColor $familyId)
            Write-U16 $bw 0
            Write-U16 $bw 0
            Write-U16 $bw 0
            Write-U16 $bw 1
            Write-U16 $bw 0
        }

        while ($fs.Position -lt $familyOffset) { $bw.Write([byte]0) }

        # uint16_t faceFamilyIds[]
        foreach ($familyId in $Mat.families) {
            Write-U16 $bw ([uint16]([uint32]$familyId -band 0xFFFF))
        }

        $bw.Flush()
    }
    finally {
        $fs.Dispose()
    }
}

$tag = if ([string]::IsNullOrWhiteSpace($AssetTag)) { "" } else { $AssetTag.Trim().ToUpperInvariant() }
if ($tag -ne "" -and $tag -ne "L" -and $tag -ne "D") { throw "AssetTag invalido '$AssetTag' (use '', 'L' ou 'D')." }

$segmentIds = Resolve-SegmentList -BaseDir $DataDir -SingleId $SegmentId -UseAll:$AllSegments -Tag $tag
$written = 0

if ([string]::IsNullOrWhiteSpace($SegmentsMapPath)) {
    $SegmentsMapPath = Join-Path $DataDir "segments_map.json"
}
$script:canonicalizeExcludeFamilyId = Build-CanonicalizeExcludeFamilyIdMap `
    -MapPath $SegmentsMapPath `
    -ExcludeStems $CanonicalizeExcludeSourceStems
if (-not $CanonicalizeHighToleranceAllFamilies) {
    $script:canonicalizeHighToleranceFamilyId = Build-CanonicalizeFamilyIdMapBySourceStems `
        -MapPath $SegmentsMapPath `
        -SourceStems $CanonicalizeHighToleranceSourceStems
}
$script:manualOrientationFixBySegmentFamily = Build-ManualOrientationFixMap -MapPath $SegmentsMapPath
$script:surfaceTypeByFamilyId = Build-SurfaceTypeByFamilyIdMap -MapPath $SegmentsMapPath

foreach ($id in $segmentIds) {
    $geoPath = Join-Path $DataDir ("S{0:D3}{1}.GEO" -f $id, $tag)
    $matPath = Join-Path $DataDir ("S{0:D3}{1}M{2}.MAT" -f $id, $tag, $Lod)
    $outPath = Join-Path $OutDir ("S{0:D3}{1}.SDR" -f $id, $tag)

    $geo = Load-Geo $geoPath
    $mat = Load-Mat $matPath
    Write-Sdr -Id $id -Geo $geo -Mat $mat -TargetPath $outPath
    $written++
    Write-Host ("SDR ok: {0}" -f $outPath)
}

Write-Host ("SDR gerados: {0}" -f $written)

if ([string]::IsNullOrWhiteSpace($OrientationReportPath)) {
    $reportSuffix = if ([string]::IsNullOrWhiteSpace($tag)) { "high" } else { $tag.ToLowerInvariant() }
    $OrientationReportPath = Join-Path $OutDir ("uv_orientation_report_{0}.json" -f $reportSuffix)
}
[pscustomobject]@{
    version = 1
    generatedAtUtc = [DateTime]::UtcNow.ToString("yyyy-MM-ddTHH:mm:ssZ")
    assetTag = $tag
    entries = @($script:orientationReportEntries.ToArray())
} | ConvertTo-Json -Depth 8 | Set-Content -LiteralPath $OrientationReportPath -Encoding UTF8
Write-Host ("UV orientation report: {0}" -f $OrientationReportPath)
