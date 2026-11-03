param(
    [int]$SegmentId = 1,
    [string]$ObjDir = "C:\Models\png\sectors\source",
    [string]$JsonPath = "C:\saturn\SaturnRingLib-main\Projects\pacote_rancing\segments_map.json",
    [string]$OutDir = "C:\saturn\SaturnRingLib-main\Projects\pacote_rancing",
    [int]$Lod = 8,
    [string]$SeamOwnershipPath = "",
    # When true, only rewrite MAT (keep existing GEO). The filtered face count
    # must remain identical to that GEO because renderer attributes are indexed
    # by face.
    [switch]$SkipGeo = $false,
    # Omit faces whose material has no map_Kd. The source face order is kept
    # until after seam ownership is applied, then GEO and MAT are compacted
    # together so their runtime indices remain aligned.
    [switch]$SkipMaterialsWithoutImages = $false,
    # Asset tag: "" => high, "L" => mid, "D" => distant independent mesh.
    [string]$AssetTag = ""
)

Set-StrictMode -Version Latest
$ErrorActionPreference = "Stop"

function Write-U16([System.IO.BinaryWriter]$bw, [uint16]$v) { $bw.Write($v) }
function Write-I16([System.IO.BinaryWriter]$bw, [int16]$v) { $bw.Write($v) }
function Write-U32([System.IO.BinaryWriter]$bw, [uint32]$v) { $bw.Write($v) }
function Write-I32([System.IO.BinaryWriter]$bw, [int32]$v) { $bw.Write($v) }

function Assert-GeoFileValid([string]$Path) {
    [byte[]]$bytes = [System.IO.File]::ReadAllBytes($Path)
    if ($bytes.Length -lt 24) { throw "GEO truncado apos escrita: $Path" }
    $magic = [uint32][System.BitConverter]::ToUInt32($bytes, 0)
    $ver = [uint16][System.BitConverter]::ToUInt16($bytes, 4)
    $payload = [uint32][System.BitConverter]::ToUInt32($bytes, 12)
    if ($magic -ne 0x314F4547) { throw "GEO magic invalido apos escrita: $Path" }
    if ($ver -ne 1) { throw "GEO versao invalida apos escrita: $Path" }
    if (($payload + 16) -ne $bytes.Length) {
        throw ("GEO payload inconsistente apos escrita: {0} payload+16={1} len={2}" -f $Path, ($payload + 16), $bytes.Length)
    }
}

function Assert-MatFileValid([string]$Path) {
    [byte[]]$bytes = [System.IO.File]::ReadAllBytes($Path)
    if ($bytes.Length -lt 20) { throw "MAT truncado apos escrita: $Path" }
    $magic = [uint32][System.BitConverter]::ToUInt32($bytes, 0)
    $ver = [uint16][System.BitConverter]::ToUInt16($bytes, 4)
    $payload = [uint32][System.BitConverter]::ToUInt32($bytes, 12)
    if ($magic -ne 0x3154414D) { throw "MAT magic invalido apos escrita: $Path" }
    if ($ver -ne 1) { throw "MAT versao invalida apos escrita: $Path" }
    if (($payload + 16) -ne $bytes.Length) {
        throw ("MAT payload inconsistente apos escrita: {0} payload+16={1} len={2}" -f $Path, ($payload + 16), $bytes.Length)
    }
}

function Normalize-MaterialFamilyName([string]$Name) {
    if ([string]::IsNullOrWhiteSpace($Name)) { return "" }
    $n = $Name.Trim()
    $n = [regex]::Replace($n, '_(8|16|32|64)(\.[^\\\/]+)?$', '', 'IgnoreCase')
    return $n
}

function Resolve-KnownMaterialFamilyOverride([string]$MaterialKey) {
    if ([string]::IsNullOrWhiteSpace($MaterialKey)) { return "" }
    if ($MaterialKey.ToLowerInvariant() -match '^branco(?:\.\d+)?$') { return "teto" }
    switch ($MaterialKey.ToLowerInvariant()) {
        # seg_009.mtl: material sem map_Kd; no conjunto atual ele pertence ao mesmo grupo
        # branco/teto já mapeado para a family "teto".
        "branco.017" { return "teto" }
        default { return "" }
    }
}

function Get-TextureStem([string]$Path) {
    if ([string]::IsNullOrWhiteSpace($Path)) { return "" }
    return [System.IO.Path]::GetFileNameWithoutExtension($Path).ToLowerInvariant()
}

function Normalize-StemKey([string]$Value) {
    if ([string]::IsNullOrWhiteSpace($Value)) { return "" }
    $stem = Get-TextureStem $Value
    if ([string]::IsNullOrWhiteSpace($stem)) { return "" }
    return ([regex]::Replace($stem, '[^a-z0-9]+', ''))
}

function Build-MaterialAliasMap([string]$MtlPath, [hashtable]$FamilyIdByName, [object[]]$Families) {
    $directTexToFamilyId = @{}
    $materialToFamilyId = @{}
    $entries = New-Object System.Collections.Generic.List[object]
    $exactTexToFamilyId = @{}

    foreach ($family in @($Families)) {
        if ($null -eq $family) { continue }
        $familyId = [uint32]$family.id
        if ($family.PSObject.Properties.Name -contains "sourceStem") {
            $sourceStem = Normalize-StemKey ([string]$family.sourceStem)
            if (-not [string]::IsNullOrWhiteSpace($sourceStem)) {
                $exactTexToFamilyId[$sourceStem] = $familyId
            }
        }
        foreach ($propName in @("variants", "imageFiles")) {
            if (-not ($family.PSObject.Properties.Name -contains $propName)) { continue }
            $node = $family.$propName
            if ($null -eq $node) { continue }
            foreach ($lodKey in @("8", "16", "32", "64")) {
                if (-not ($node.PSObject.Properties.Name -contains $lodKey)) { continue }
                $variantStem = Normalize-StemKey ([string]$node.$lodKey)
                if ([string]::IsNullOrWhiteSpace($variantStem)) { continue }
                $exactTexToFamilyId[$variantStem] = $familyId
            }
        }
    }

    if (-not (Test-Path -LiteralPath $MtlPath)) {
        return $materialToFamilyId
    }

    # Only this segment's MTL may resolve its material names. Scanning the whole
    # LOD directory makes later files overwrite equal names with another TGA.
    $mtlFiles = @((Get-Item -LiteralPath $MtlPath -ErrorAction Stop))
    foreach ($mtl in $mtlFiles) {
        $currentName = ""
        foreach ($line in Get-Content -LiteralPath $mtl.FullName) {
            $t = $line.Trim()
            if ($t.StartsWith("newmtl ")) {
                # Preserve the exact Blender material token.  Numeric suffixes
                # such as .152/.155 can point to different TGAs in the same MTL;
                # collapsing both to one normalized key makes the last map_Kd
                # silently overwrite the earlier face binding.
                $currentName = ($t.Substring(7).Trim()).ToLowerInvariant()
                continue
            }
            if ([string]::IsNullOrWhiteSpace($currentName)) { continue }
            if ($t -notmatch '^(?i)map_Kd\s+(.+)$') { continue }

            $texStem = Normalize-StemKey $Matches[1].Trim()
            if ([string]::IsNullOrWhiteSpace($texStem)) { continue }
            $entries.Add([pscustomobject]@{
                material = $currentName
                texStem = $texStem
            }) | Out-Null
        }
    }

    foreach ($e in $entries) {
        if ($exactTexToFamilyId.ContainsKey($e.texStem)) {
            $familyId = [uint32]$exactTexToFamilyId[$e.texStem]
            $directTexToFamilyId[$e.texStem] = $familyId
            $materialToFamilyId[$e.material] = $familyId
            continue
        }
        if ($FamilyIdByName.ContainsKey($e.material)) {
            $familyId = [uint32]$FamilyIdByName[$e.material]
            $directTexToFamilyId[$e.texStem] = $familyId
            $materialToFamilyId[$e.material] = $familyId
        }
    }

    foreach ($e in $entries) {
        if ($materialToFamilyId.ContainsKey($e.material)) { continue }
        if (-not $directTexToFamilyId.ContainsKey($e.texStem)) { continue }
        $materialToFamilyId[$e.material] = [uint32]$directTexToFamilyId[$e.texStem]
    }

    return $materialToFamilyId
}

function Get-MaterialsWithImageReference([string]$MtlPath) {
    $materials = New-Object 'System.Collections.Generic.HashSet[string]' ([System.StringComparer]::OrdinalIgnoreCase)
    if (-not (Test-Path -LiteralPath $MtlPath)) { return ,$materials }

    $currentName = ""
    foreach ($line in Get-Content -LiteralPath $MtlPath) {
        $t = $line.Trim()
        if ($t.StartsWith("newmtl ", [System.StringComparison]::OrdinalIgnoreCase)) {
            $currentName = $t.Substring(7).Trim()
            continue
        }
        if ([string]::IsNullOrWhiteSpace($currentName)) { continue }
        if ($t -notmatch '^(?i)map_Kd\s+(.+)$') { continue }
        if ([string]::IsNullOrWhiteSpace($Matches[1].Trim().Trim('"'))) { continue }
        [void]$materials.Add($currentName)
    }
    return ,$materials
}

function To-Fxp32([double]$v) {
    # Convert float to 16.16 fixed point with saturation to int32 range.
    $scaled = [double]$v * 65536.0
    if ($scaled -lt [double][int]::MinValue) { return [int32][int]::MinValue }
    if ($scaled -gt [double][int]::MaxValue) { return [int32][int]::MaxValue }
    return [int32][Math]::Round($scaled)
}

function To-I16Uv([double]$v) {
    $scaled = [int][Math]::Round($v * 32767.0)
    if ($scaled -lt -32768) { $scaled = -32768 }
    if ($scaled -gt 32767) { $scaled = 32767 }
    return [int16]$scaled
}

function Convert-FaceUvAxisToI16 {
    param(
        [double[]]$Values,
        [bool]$NormalizeForOrientation
    )

    $encoded = New-Object System.Collections.Generic.List[int16]
    if ($null -eq $Values -or $Values.Count -eq 0) {
        return ,([int16[]]@())
    }

    # GEO keeps UVs only as temporary orientation metadata for the SDR builder.
    # Blender legitimately exports tiled UVs below 0 or above 1. Quantizing those
    # absolute values used to clamp several/all corners to the same int16 value,
    # which destroyed the face orientation before SDR canonicalization.
    if ($NormalizeForOrientation -and $Values.Count -eq 4) {
        [double]$minValue = ($Values | Measure-Object -Minimum).Minimum
        [double]$maxValue = ($Values | Measure-Object -Maximum).Maximum
        [double]$span = $maxValue - $minValue
        if ([Math]::Abs($span) -gt 1.0e-12) {
            foreach ($value in $Values) {
                $normalized = ([double]$value - $minValue) / $span
                $encoded.Add((To-I16Uv $normalized)) | Out-Null
            }
            return ,([int16[]]$encoded.ToArray())
        }
    }

    foreach ($value in $Values) {
        $encoded.Add((To-I16Uv ([double]$value))) | Out-Null
    }
    return ,([int16[]]$encoded.ToArray())
}

function Get-SeamDropIndexSet {
    param(
        [string]$Path,
        [int]$LodValue,
        [int]$SegId
    )

    $set = New-Object 'System.Collections.Generic.HashSet[int]'
    if ([string]::IsNullOrWhiteSpace($Path)) { return ,$set }
    if (-not (Test-Path -LiteralPath $Path)) { return ,$set }

    try {
        $json = Get-Content -LiteralPath $Path -Raw | ConvertFrom-Json
    }
    catch {
        Write-Host ("Aviso: falha ao ler mapa de costura '{0}': {1}" -f $Path, $_.Exception.Message)
        return ,$set
    }
    if ($null -eq $json -or -not ($json.PSObject.Properties.Name -contains "entries")) { return ,$set }

    foreach ($entry in @($json.entries)) {
        if ($null -eq $entry) { continue }
        if ([int]$entry.lod -ne $LodValue) { continue }
        if ([int]$entry.segmentId -ne $SegId) { continue }
        foreach ($idx in @($entry.dropFaceIndices)) {
            [void]$set.Add([int]$idx)
        }
        break
    }
    return ,$set
}

if (-not (Test-Path $ObjDir)) { throw "ObjDir nao encontrado: $ObjDir" }
if (-not (Test-Path $JsonPath)) { throw "JSON nao encontrado: $JsonPath" }
New-Item -Path $OutDir -ItemType Directory -Force | Out-Null

$objName = ("seg_{0:D3}.obj" -f $SegmentId)
$objPath = Join-Path $ObjDir $objName
if (-not (Test-Path $objPath)) { throw "OBJ nao encontrado: $objPath" }

$jsonFile = Get-Item -LiteralPath $JsonPath
$jsonCacheKey = "{0}|{1}|{2}" -f $jsonFile.FullName, $jsonFile.Length, $jsonFile.LastWriteTimeUtc.Ticks
$jsonCacheVariable = Get-Variable -Name InterlagosComponentJsonCache -Scope Global -ErrorAction SilentlyContinue
if ($null -eq $jsonCacheVariable -or $jsonCacheVariable.Value.Key -ne $jsonCacheKey) {
    $parsedJson = Get-Content -LiteralPath $JsonPath -Raw | ConvertFrom-Json
    Set-Variable -Name InterlagosComponentJsonCache -Scope Global -Value @{ Key = $jsonCacheKey; Json = $parsedJson }
}
$json = (Get-Variable -Name InterlagosComponentJsonCache -Scope Global).Value.Json
$segNode = $json.segments | Where-Object { [int]$_.id -eq $SegmentId } | Select-Object -First 1
$familyIdByName = @{}
$uvUnwrapFamilyId = @{}
foreach ($family in @($json.textureFamilies)) {
    if ($null -eq $family) { continue }
    $familyId = [uint32]$family.id
    if ($family.PSObject.Properties.Name -contains "uvUnwrap" -and $null -ne $family.uvUnwrap) {
        $uvUnwrapFamilyId[$familyId] = $true
    }
    if (-not ($family.PSObject.Properties.Name -contains "name")) { continue }
    $familyName = [string]$family.name
    if ([string]::IsNullOrWhiteSpace($familyName)) { continue }
    $familyIdByName[$familyName.ToLowerInvariant()] = $familyId
    if ($family.PSObject.Properties.Name -contains "aliases" -and $family.aliases) {
        foreach ($alias in @($family.aliases)) {
            $aliasName = [string]$alias
            if ([string]::IsNullOrWhiteSpace($aliasName)) { continue }
            $familyIdByName[$aliasName.ToLowerInvariant()] = $familyId
        }
    }
}
$mtlPath = [System.IO.Path]::ChangeExtension($objPath, ".mtl")
$materialAliasToFamilyId = Build-MaterialAliasMap -MtlPath $mtlPath -FamilyIdByName $familyIdByName -Families @($json.textureFamilies)
$materialsWithImageReference = Get-MaterialsWithImageReference -MtlPath $mtlPath
$hasSegmentMap = $true
if (-not $segNode) {
    $hasSegmentMap = $false
    Write-Host ("AVISO: Segmento {0} nao encontrado em segments_map.json. MAT sera gerado com materialId=0 para todas as faces." -f $SegmentId)
}
$faceFamilies = @()
# The legacy per-face map is indexed by lod_0 faces. A reduced lod_2 OBJ has
# its own topology, so its family IDs must come from its own usemtl/MTL stream.
$useHighFaceMap = $AssetTag.Trim().ToUpperInvariant() -ne "D"
if ($useHighFaceMap -and $hasSegmentMap -and $segNode.PSObject.Properties.Name -contains "faces" -and $segNode.faces) {
    $faceFamilies = @(
        $segNode.faces |
            Sort-Object { [int]$_.index } |
            ForEach-Object {
                if ($null -eq $_.familyId) { [uint32]0 } else { [uint32][Math]::Max(0, [int]$_.familyId) }
            }
    )
}
if ($useHighFaceMap -and ($faceFamilies.Count -eq 0) -and $hasSegmentMap -and $segNode.PSObject.Properties.Name -contains "faceTextureFamily" -and $segNode.faceTextureFamily) {
    $faceFamilies = @($segNode.faceTextureFamily | ForEach-Object { [uint32]$_ })
}

$verts = New-Object System.Collections.Generic.List[object]
$uvs = New-Object System.Collections.Generic.List[object]
$faces = New-Object System.Collections.Generic.List[object]
$objFaceFamilies = New-Object System.Collections.Generic.List[uint32]
$objFaceHasImageReference = New-Object System.Collections.Generic.List[bool]
$currentMaterialFamilyId = [uint32]0
$currentMaterialHasImageReference = $false

$lines = Get-Content -LiteralPath $objPath
foreach ($line in $lines) {
    $t = $line.Trim()
    if ($t.Length -eq 0 -or $t.StartsWith("#")) { continue }

    if ($t.StartsWith("v ")) {
        $p = $t.Split(" ", [System.StringSplitOptions]::RemoveEmptyEntries)
        if ($p.Count -ge 4) {
            $verts.Add([PSCustomObject]@{
                x = [double]$p[1]
                y = [double]$p[2]
                z = [double]$p[3]
            }) | Out-Null
        }
        continue
    }

    if ($t.StartsWith("vt ")) {
        $p = $t.Split(" ", [System.StringSplitOptions]::RemoveEmptyEntries)
        if ($p.Count -ge 3) {
            $uvs.Add([PSCustomObject]@{
                u = [double]$p[1]
                v = [double]$p[2]
            }) | Out-Null
        }
        continue
    }

    if ($t.StartsWith("usemtl ")) {
        $matName = $t.Substring(7).Trim()
        $exactKey = $matName.ToLowerInvariant()
        $currentMaterialHasImageReference = $materialsWithImageReference.Contains($matName)
        $familyName = Normalize-MaterialFamilyName $matName
        $key = $familyName.ToLowerInvariant()
        if ($materialAliasToFamilyId.ContainsKey($exactKey)) {
            $currentMaterialFamilyId = [uint32]$materialAliasToFamilyId[$exactKey]
        }
        elseif ($materialAliasToFamilyId.ContainsKey($key)) {
            $currentMaterialFamilyId = [uint32]$materialAliasToFamilyId[$key]
        }
        elseif ($familyIdByName.ContainsKey($key)) {
            $currentMaterialFamilyId = [uint32]$familyIdByName[$key]
        }
        else {
            $overrideFamily = if ($SkipMaterialsWithoutImages) { "" } else { Resolve-KnownMaterialFamilyOverride $key }
            if (-not [string]::IsNullOrWhiteSpace($overrideFamily) -and
                $familyIdByName.ContainsKey($overrideFamily.ToLowerInvariant())) {
                $currentMaterialFamilyId = [uint32]$familyIdByName[$overrideFamily.ToLowerInvariant()]
            }
            else {
                $currentMaterialFamilyId = [uint32]0
            }
        }
        continue
    }

    if ($t.StartsWith("f ")) {
        $p = $t.Split(" ", [System.StringSplitOptions]::RemoveEmptyEntries)
        if ($p.Count -lt 4) { continue }
        $corners = @()
        for ($i = 1; $i -lt $p.Count; $i++) {
            $tok = $p[$i]
            $parts = $tok.Split("/")
            $vi = if ($parts.Count -ge 1 -and $parts[0].Length -gt 0) { [int]$parts[0] } else { 0 }
            $ti = if ($parts.Count -ge 2 -and $parts[1].Length -gt 0) { [int]$parts[1] } else { 0 }
            if ($vi -le 0) { throw "Face com indice de vertice invalido: '$tok' em $objName" }
            $corners += ,([PSCustomObject]@{ vi = $vi - 1; ti = [Math]::Max(0, $ti - 1) })
        }
        if ($corners.Count -gt 4) {
            # Fan triangulation for n-gons: (0, i, i+1)
            for ($i = 1; $i -lt ($corners.Count - 1); $i++) {
                $faces.Add(@($corners[0], $corners[$i], $corners[$i + 1])) | Out-Null
                $objFaceFamilies.Add([uint32]$currentMaterialFamilyId) | Out-Null
                $objFaceHasImageReference.Add([bool]$currentMaterialHasImageReference) | Out-Null
            }
        } else {
            $faces.Add($corners) | Out-Null
            $objFaceFamilies.Add([uint32]$currentMaterialFamilyId) | Out-Null
            $objFaceHasImageReference.Add([bool]$currentMaterialHasImageReference) | Out-Null
        }
    }
}

if ($verts.Count -eq 0 -or $faces.Count -eq 0) {
    throw "OBJ sem vertices/faces suficientes: $objPath"
}
if ($objFaceFamilies.Count -eq $faces.Count -and $objFaceFamilies.Count -gt 0) {
    # A per-face UV-unwrapped variant from the fresh map cannot be inferred from
    # usemtl and is authoritative.  For ordinary faces retain each OBJ group's
    # own LOD material binding; use the map only as fallback for unresolved
    # helper materials.
    $mergedFaceFamilies = New-Object System.Collections.Generic.List[uint32]
    for ($i = 0; $i -lt $objFaceFamilies.Count; $i++) {
        if ($SkipMaterialsWithoutImages -and
            $i -lt $objFaceHasImageReference.Count -and
            -not [bool]$objFaceHasImageReference[$i]) {
            $mergedFaceFamilies.Add([uint32]0) | Out-Null
            continue
        }

        $mapped = if ($i -lt $faceFamilies.Count) { [uint32]$faceFamilies[$i] } else { [uint32]0 }
        if ($mapped -ne 0 -and $uvUnwrapFamilyId.ContainsKey($mapped)) {
            $mergedFaceFamilies.Add($mapped) | Out-Null
            continue
        }

        $resolved = [uint32]$objFaceFamilies[$i]
        if ($resolved -ne 0) {
            $mergedFaceFamilies.Add($resolved) | Out-Null
        }
        else {
            $mergedFaceFamilies.Add($mapped) | Out-Null
        }
    }
    $faceFamilies = @($mergedFaceFamilies.ToArray())
}

# Remove faces duplicadas de costura (ownership por segmento/LOD), quando fornecido.
$dropFaceIndexSet = Get-SeamDropIndexSet -Path $SeamOwnershipPath -LodValue $Lod -SegId $SegmentId
if ($dropFaceIndexSet.Count -gt 0) {
    $filteredFaces = New-Object System.Collections.Generic.List[object]
    $filteredFamilies = New-Object System.Collections.Generic.List[uint32]
    $filteredImageReferences = New-Object System.Collections.Generic.List[bool]
    for ($i = 0; $i -lt $faces.Count; $i++) {
        if ($dropFaceIndexSet.Contains($i)) { continue }
        $filteredFaces.Add($faces[$i]) | Out-Null
        if ($i -lt $faceFamilies.Count) {
            $filteredFamilies.Add([uint32]$faceFamilies[$i]) | Out-Null
        }
        else {
            $filteredFamilies.Add([uint32]0) | Out-Null
        }
        $hasImageReference = $i -lt $objFaceHasImageReference.Count -and
            [bool]$objFaceHasImageReference[$i]
        $filteredImageReferences.Add($hasImageReference) | Out-Null
    }
    $removedCount = $faces.Count - $filteredFaces.Count
    if ($removedCount -gt 0) {
        Write-Host ("Seam dedup SEG_{0:D3} LOD{1}: -{2} face(s)" -f $SegmentId, $Lod, $removedCount)
    }
    $faces = $filteredFaces
    $faceFamilies = @($filteredFamilies.ToArray())
    $objFaceHasImageReference = $filteredImageReferences
}

# The fresh family map intentionally carries a zero family for image-less
# source materials until this point.  Earlier removal would shift the source
# face indexes used by seam ownership and optional UV-unwrapped families.  Now
# compact GEO and MAT in the same pass, so no familyId=0 face reaches RDR.
if ($SkipMaterialsWithoutImages) {
    if ($faceFamilies.Count -ne $faces.Count -or
        $objFaceHasImageReference.Count -ne $faces.Count) {
        throw ("Face metadata desalinhada antes de remover material sem imagem: seg={0} lod={1} geo={2} families={3} imageRefs={4}" -f
            $SegmentId, $Lod, $faces.Count, $faceFamilies.Count, $objFaceHasImageReference.Count)
    }

    $texturedFaces = New-Object System.Collections.Generic.List[object]
    $texturedFamilies = New-Object System.Collections.Generic.List[uint32]
    $droppedUntexturedFaces = 0
    for ($i = 0; $i -lt $faces.Count; $i++) {
        if (-not [bool]$objFaceHasImageReference[$i]) {
            $droppedUntexturedFaces++
            continue
        }
        $familyId = [uint32]$faceFamilies[$i]
        if ($familyId -eq 0) {
            throw ("Face com map_Kd ficou sem familyId: seg={0} lod={1} face={2}" -f $SegmentId, $Lod, $i)
        }
        $texturedFaces.Add($faces[$i]) | Out-Null
        $texturedFamilies.Add($familyId) | Out-Null
    }
    if ($texturedFaces.Count -eq 0) {
        throw ("Segmento sem faces texturizadas apos filtrar map_Kd: seg={0} lod={1}" -f $SegmentId, $Lod)
    }
    if ($droppedUntexturedFaces -gt 0) {
        Write-Host ("Materiais sem imagem removidos SEG_{0:D3} LOD{1}: -{2} face(s)" -f
            $SegmentId, $Lod, $droppedUntexturedFaces)
    }
    $faces = $texturedFaces
    $faceFamilies = @($texturedFamilies.ToArray())
}

$tag = if ([string]::IsNullOrWhiteSpace($AssetTag)) { "" } else { $AssetTag.Trim().ToUpperInvariant() }
if ($tag -ne "" -and $tag -ne "L" -and $tag -ne "D") {
    throw "AssetTag invalido '$AssetTag' (use '', 'L' ou 'D')."
}
if ($tag -eq "D") {
    if ($faceFamilies.Count -ne $faces.Count -or @($faceFamilies | Where-Object { $_ -eq 0 }).Count -gt 0) {
        throw ("LOD2 sem familia valida para cada face: seg={0} faces={1} families={2}" -f
            $SegmentId, $faces.Count, $faceFamilies.Count)
    }
}
$geoShortPath = Join-Path $OutDir ("S{0:D3}{1}.GEO" -f $SegmentId, $tag)
$matShortPath = Join-Path $OutDir ("S{0:D3}{1}M{2}.MAT" -f $SegmentId, $tag, $Lod)
$geoTempPath = "$geoShortPath.tmp"
$matTempPath = "$matShortPath.tmp"

# GEO (optional skip: keep high-detail mesh from lod_0)
if (-not $SkipGeo) {
    $geoFs = [System.IO.File]::Open($geoTempPath, [System.IO.FileMode]::Create, [System.IO.FileAccess]::Write, [System.IO.FileShare]::None)
    try {
        $bw = New-Object System.IO.BinaryWriter($geoFs)
        # FileHeader
        $geoPayloadBytes = [uint32](8 + ($verts.Count * 12) + ($faces.Count * 28))
        Write-U32 $bw 0x314F4547 # GEO1
        Write-U16 $bw 1
        Write-U16 $bw 0
        Write-U32 $bw ([uint32]$SegmentId)
        Write-U32 $bw $geoPayloadBytes
        # GeoHeader
        Write-U32 $bw ([uint32]$verts.Count)
        Write-U32 $bw ([uint32]$faces.Count)
        # Vertices
        foreach ($v in $verts) {
            Write-I32 $bw (To-Fxp32 $v.x)
            Write-I32 $bw (To-Fxp32 $v.y)
            Write-I32 $bw (To-Fxp32 $v.z)
        }
        # Faces
        foreach ($f in $faces) {
            $kind = [byte]$f.Count
            if ($kind -ne 3 -and $kind -ne 4) { $kind = 3 }

            $vi = @(0,0,0,0)
            $uu = @(0,0,0,0)
            $vv = @(0,0,0,0)
            $rawU = New-Object System.Collections.Generic.List[double]
            $rawV = New-Object System.Collections.Generic.List[double]
            for ($i = 0; $i -lt $f.Count; $i++) {
                $c = $f[$i]
                if ($c.vi -lt 0 -or $c.vi -ge $verts.Count) { throw "Indice de vertice fora do range na face" }
                $vi[$i] = [uint16]$c.vi
                if ($c.ti -ge 0 -and $c.ti -lt $uvs.Count) {
                    $u = [double]$uvs[$c.ti].u
                    $v = [double]$uvs[$c.ti].v
                    $rawU.Add($u) | Out-Null
                    $rawV.Add($v) | Out-Null
                }
                else {
                    $rawU.Add(0.0) | Out-Null
                    $rawV.Add(0.0) | Out-Null
                }
            }
            $normalizeQuadUv = ($kind -eq 4 -and $rawU.Count -eq 4 -and $rawV.Count -eq 4)
            [int16[]]$encodedU = Convert-FaceUvAxisToI16 -Values ([double[]]$rawU.ToArray()) -NormalizeForOrientation $normalizeQuadUv
            [int16[]]$encodedV = Convert-FaceUvAxisToI16 -Values ([double[]]$rawV.ToArray()) -NormalizeForOrientation $normalizeQuadUv
            for ($i = 0; $i -lt $f.Count; $i++) {
                $uu[$i] = $encodedU[$i]
                $vv[$i] = $encodedV[$i]
            }
            for ($i = 0; $i -lt 4; $i++) { Write-U16 $bw ([uint16]$vi[$i]) }
            for ($i = 0; $i -lt 4; $i++) { Write-I16 $bw ([int16]$uu[$i]) }
            for ($i = 0; $i -lt 4; $i++) { Write-I16 $bw ([int16]$vv[$i]) }
            $bw.Write([byte]$kind)
            $bw.Write([byte]0)
            Write-U16 $bw 0
        }
        $bw.Flush()
        $bw.Dispose()
    } finally {
        $geoFs.Close()
    }
    Assert-GeoFileValid -Path $geoTempPath
    Move-Item -LiteralPath $geoTempPath -Destination $geoShortPath -Force
}
else {
    if (-not (Test-Path -LiteralPath $geoShortPath)) {
        throw ("SkipGeo mas GEO ausente: {0}" -f $geoShortPath)
    }
    [byte[]]$existingGeoBytes = [System.IO.File]::ReadAllBytes($geoShortPath)
    if ($existingGeoBytes.Length -lt 24) {
        throw ("SkipGeo mas GEO invalido: {0}" -f $geoShortPath)
    }
    $existingGeoFaceCount = [int][System.BitConverter]::ToUInt32($existingGeoBytes, 20)
    if ($existingGeoFaceCount -ne $faces.Count) {
        throw ("SkipGeo exige o mesmo contrato de faces: seg={0} GEO={1} MAT={2} fonte={3}" -f
            $SegmentId, $existingGeoFaceCount, $faces.Count, $objPath)
    }
    Write-Host ("SkipGeo: reutilizando {0}" -f $geoShortPath)
}

# MAT
$matFs = [System.IO.File]::Open($matTempPath, [System.IO.FileMode]::Create, [System.IO.FileAccess]::Write, [System.IO.FileShare]::None)
try {
    $bw = New-Object System.IO.BinaryWriter($matFs)
    $matPayloadBytes = [uint32](4 + ($faces.Count * 4))
    Write-U32 $bw 0x3154414D # MAT1
    Write-U16 $bw 1
    Write-U16 $bw 0
    Write-U32 $bw ([uint32]$SegmentId)
    Write-U32 $bw $matPayloadBytes
    # MatHeader
    Write-U32 $bw ([uint32]$faces.Count)
    # Bindings
    for ($i = 0; $i -lt $faces.Count; $i++) {
        $mid = [uint32]0
        if ($i -lt $faceFamilies.Count) { $mid = [uint32]$faceFamilies[$i] }
        Write-U32 $bw $mid
    }
    $bw.Flush()
    $bw.Dispose()
} finally {
    $matFs.Close()
}
Assert-MatFileValid -Path $matTempPath
Move-Item -LiteralPath $matTempPath -Destination $matShortPath -Force

if (-not $SkipGeo) {
    Write-Host ("OK GEO: {0}" -f $geoShortPath)
}
Write-Host ("OK MAT: {0}" -f $matShortPath)
Write-Host ("Verts:{0} Faces:{1} Families:{2} SkipGeo:{3}" -f $verts.Count, $faces.Count, $faceFamilies.Count, [int][bool]$SkipGeo)
