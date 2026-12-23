#include "recovered_services.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <limits>
#include <memory>
#include <new>
#include <string>

#include "D3DFile_Templates.inc"

namespace {

constexpr HRESULT kFailure = static_cast<HRESULT>(0x80004005u);
constexpr HRESULT kNoMoreObjects = static_cast<HRESULT>(0x88760367u);
constexpr float kNormalFallbackThreshold = 0.1f;
constexpr float kUnitScale = -1.0f;
constexpr DWORD kWorldTransform = 1;
constexpr DWORD kTriangleList = 4;
constexpr DWORD kVertexFormatXYZNormalTexture = 0x112;
constexpr DWORD kDrawWait = 1;

const GUID kFrameGuid = {0x3D82AB46u, 0x62DA, 0x11CF,
                         {0xAB, 0x39, 0x00, 0x20, 0xAF, 0x71, 0xE4, 0x33}};
const GUID kMeshGuid = {0x3D82AB44u, 0x62DA, 0x11CF,
                        {0xAB, 0x39, 0x00, 0x20, 0xAF, 0x71, 0xE4, 0x33}};
const GUID kMaterialGuid = {0x3D82AB4Du, 0x62DA, 0x11CF,
                            {0xAB, 0x39, 0x00, 0x20, 0xAF, 0x71, 0xE4, 0x33}};
const GUID kMeshTextureCoordsGuid = {0xF6F23F40u, 0x7686, 0x11CF,
                                    {0x8F, 0x52, 0x00, 0x40, 0x33, 0x35, 0x94, 0xA3}};
const GUID kFrameTransformMatrixGuid = {0xF6F23F41u, 0x7686, 0x11CF,
                                        {0x8F, 0x52, 0x00, 0x40, 0x33, 0x35, 0x94, 0xA3}};
const GUID kMeshMaterialListGuid = {0xF6F23F42u, 0x7686, 0x11CF,
                                    {0x8F, 0x52, 0x00, 0x40, 0x33, 0x35, 0x94, 0xA3}};
const GUID kMeshNormalsGuid = {0xF6F23F43u, 0x7686, 0x11CF,
                               {0x8F, 0x52, 0x00, 0x40, 0x33, 0x35, 0x94, 0xA3}};

bool SameGuid(const GUID* left, const GUID& right) {
    return left != nullptr && std::memcmp(left, &right, sizeof(GUID)) == 0;
}

float& MatrixValue(D3DMATRIX& matrix, int row, int column) {
    return reinterpret_cast<float*>(&matrix)[row * 4 + column];
}

const float& MatrixValue(const D3DMATRIX& matrix, int row, int column) {
    return reinterpret_cast<const float*>(&matrix)[row * 4 + column];
}

bool GetObjectData(IDirectXFileData* object, DWORD& size, void*& data) {
    data = nullptr;
    size = 0;
    return object != nullptr && SUCCEEDED(object->GetData(nullptr, &size, &data));
}

bool GetObjectType(IDirectXFileData* object, const GUID*& type) {
    type = nullptr;
    if (object == nullptr) return false;
    const GUID* objectType = nullptr;
    if (FAILED(object->GetType(&objectType)) || objectType == nullptr) return false;
    type = objectType;
    return true;
}

bool GetObjectName(IDirectXFileData* object,
                   std::unique_ptr<char[]>& name, DWORD& size) {
    name.reset();
    size = 0;
    if (object == nullptr) return false;

    // GetName takes a caller-owned buffer. A null buffer queries its required
    // length; the second call fills the allocated storage.
    if (FAILED(object->GetName(nullptr, &size)) && size == 0)
        return false;
    if (size == 0)
        return true;

    name.reset(new (std::nothrow) char[size]);
    if (!name) return false;
    DWORD capacity = size;
    if (FAILED(object->GetName(name.get(), &capacity))) {
        name.reset();
        size = 0;
        return false;
    }
    size = capacity;
    return true;
}

IDirectXFileData* QueryDataObject(IDirectXFileObject* object) {
    if (object == nullptr) return nullptr;
    IDirectXFileData* data = nullptr;
    if (FAILED(object->QueryInterface(IID_IDirectXFileData,
                                      reinterpret_cast<void**>(&data))))
        return nullptr;
    return data;
}

bool EqualNameIgnoreCase(const char* left, const char* right) {
    if (left == nullptr || right == nullptr) return left == right;
    while (*left != '\0' && *right != '\0') {
        unsigned char a = static_cast<unsigned char>(*left++);
        unsigned char b = static_cast<unsigned char>(*right++);
        if (a >= 'A' && a <= 'Z') a = static_cast<unsigned char>(a + ('a' - 'A'));
        if (b >= 'A' && b <= 'Z') b = static_cast<unsigned char>(b + ('a' - 'A'));
        if (a != b) return false;
    }
    return *left == *right;
}

struct FindMeshRecord {
    char* name;
    CD3DFileObject* object;
};

HRESULT ParseTopLevelObjects(IDirectXFileEnumObject* enumerator,
                             CD3DFileObject* root) {
    if (enumerator == nullptr || root == nullptr) return kFailure;

    for (;;) {
        IDirectXFileData* object = nullptr;
        const HRESULT next = enumerator->GetNextDataObject(&object);
        if (FAILED(next)) return next;

        const GUID* type = nullptr;
        if (GetObjectType(object, type)) {
            if (SameGuid(type, kFrameGuid)) {
                ParseFrame(object, root);
            } else if (SameGuid(type, kMeshGuid)) {
                ParseMesh(object, root);
            }
        }
        object->Release();
    }
}

HRESULT LoadFileObjects(IDirectXFileEnumObject* enumerator,
                        CD3DFileObject*& root) {
    root = new (std::nothrow) CD3DFileObject(const_cast<char*>("D3DFile_Root"));
    if (root == nullptr) return kFailure;

    const HRESULT hr = ParseTopLevelObjects(enumerator, root);
    if (hr == kNoMoreObjects) return S_OK;
    delete root;
    root = nullptr;
    return hr;
}

void ApplyFaceMaterials(CD3DFileObject* mesh, DWORD* meshFaces,
                        DWORD faceCount, const DWORD* materialData,
                        DWORD materialDataSize) {
    if (mesh == nullptr || materialData == nullptr || materialDataSize < 8) return;
    const DWORD materialCount = materialData[0];
    const DWORD declaredFaces = materialData[1];
    const DWORD availableWords = (materialDataSize - 8) / sizeof(DWORD);

    // ParseMesh in the original binary assigns every face to material zero
    // when there is exactly one material or when the assignment count differs
    // from the mesh face count. Keep malformed/truncated lists on that same
    // fallback path instead of reading past the DirectX data buffer.
    if (materialCount == 1 || declaredFaces != faceCount ||
        availableWords < declaredFaces) {
        mesh->AddFace(0, meshFaces, faceCount);
        return;
    }

    const DWORD* faceMaterials = materialData + 2;

    for (DWORD material = 0; material < materialCount; ++material) {
        for (DWORD face = 0; face < declaredFaces; ++face) {
            if (faceMaterials[face] == material)
                mesh->AddFace(material, GetFace(meshFaces, face), 1);
        }
    }
}

void TransformMeshVertices(CD3DFileObject* object, D3DMATRIX& rotation) {
    D3DVERTEX* vertices = nullptr;
    DWORD count = 0;
    if (object == nullptr || FAILED(object->GetMeshGeometry(&vertices, &count, nullptr, nullptr)))
        return;

    for (DWORD i = 0; i < count; ++i) {
        D3DVERTEX transformed = vertices[i];
        D3DMath_VertexMatrixMultiply(transformed, vertices[i], rotation);
        vertices[i] = transformed;
    }
}

} // namespace

DWORD* GetFace(DWORD* faceData, DWORD face) {
    while (faceData != nullptr && face-- != 0) faceData += faceData[0] + 1;
    return faceData;
}

DWORD GetNumIndices(DWORD* faceData, DWORD faceCount) {
    DWORD indices = 0;
    for (DWORD face = 0; face < faceCount && faceData != nullptr; ++face) {
        const DWORD vertices = faceData[0];
        if (vertices >= 3 && vertices - 2 <= (std::numeric_limits<DWORD>::max() - indices) / 3)
            indices += (vertices - 2) * 3;
        faceData += vertices + 1;
    }
    return indices;
}

void CD3DFileObject::AddNext(CD3DFileObject* next) {
    if (m_pNext != nullptr) m_pNext->AddNext(next);
    else m_pNext = next;
}

void CD3DFileObject::AddChild(CD3DFileObject* child) {
    if (m_pChild != nullptr) m_pChild->AddNext(child);
    else m_pChild = child;
}

CD3DFileObject::CD3DFileObject(char* name)
    : m_pNext(nullptr),
      m_pChild(nullptr),
      m_bHasMeshData(0),
      m_dwNumMaterials(0),
      m_bHasAlpha(0),
      m_dwNumVertices(0),
      m_pVertices(nullptr),
      m_dwNumIndices(0),
      m_pIndices(nullptr) {
    m_strName[0] = '\0';
    if (name != nullptr) SetName(name);
    D3DUtil_SetIdentityMatrix(m_mat);

    // The original initializes slot zero before clearing the complete table;
    // preserve the resulting table bytes and then initialize the white pass.
    D3DUtil_InitMaterial(m_Material[0].material, 1.0f, 1.0f, 1.0f, 1.0f);
    std::memset(m_Material, 0, sizeof(m_Material));
    D3DUtil_InitMaterial(m_WhiteMaterial, 1.0f, 1.0f, 1.0f, 1.0f);
    float* emissive = reinterpret_cast<float*>(
        reinterpret_cast<BYTE*>(&m_WhiteMaterial) + 0x30);
    emissive[0] = 0.3f;
    emissive[1] = 0.3f;
    emissive[2] = 0.3f;
    emissive[3] = 0.3f;
}

CD3DFileObject::~CD3DFileObject() {
    delete m_pChild;
    m_pChild = nullptr;
    delete m_pNext;
    m_pNext = nullptr;
    delete[] m_pVertices;
    m_pVertices = nullptr;
    delete[] m_pIndices;
    m_pIndices = nullptr;
}

void CD3DFileObject::SetMatrix(D3DMATRIX* matrix) {
    if (matrix != nullptr) std::memcpy(&m_mat, matrix, sizeof(m_mat));
}

void CD3DFileObject::SetNormals(D3DVECTOR* normals) {
    if (normals == nullptr || m_pVertices == nullptr) return;
    for (DWORD i = 0; i < m_dwNumVertices; ++i) {
        m_pVertices[i].nx = normals[i].x;
        m_pVertices[i].ny = normals[i].y;
        m_pVertices[i].nz = normals[i].z;
    }
}

void CD3DFileObject::SetTextureCoords(float* coordinates) {
    if (coordinates == nullptr || m_pVertices == nullptr) return;
    for (DWORD i = 0; i < m_dwNumVertices; ++i) {
        m_pVertices[i].tu = coordinates[i * 2];
        m_pVertices[i].tv = coordinates[i * 2 + 1];
    }
}

void CD3DFileObject::SetMaterialData(DWORD materialIndex,
                                    D3DMATERIAL7* material,
                                    char* name) {
    if (materialIndex >= 16 || material == nullptr) return;
    MeshMaterialData& target = m_Material[materialIndex];
    std::memcpy(&target.material, material, sizeof(D3DMATERIAL7));
    target.name[0] = '\0';
    if (name != nullptr) {
        std::strncpy(target.name, name, sizeof(target.name) - 1);
        target.name[sizeof(target.name) - 1] = '\0';
    }
    const float alpha = *reinterpret_cast<const float*>(
        reinterpret_cast<const BYTE*>(&target.material) + 0x0c);
    if (alpha < 1.0f) m_bHasAlpha = 1;
}

void CD3DFileObject::AddFace(DWORD materialIndex, DWORD* faces,
                             DWORD faceCount) {
    if (materialIndex >= 16 || faces == nullptr || m_pIndices == nullptr) return;
    if (m_dwNumMaterials < materialIndex + 1)
        m_dwNumMaterials = materialIndex + 1;

    WORD* output = m_pIndices;
    for (DWORD i = 0; i <= materialIndex; ++i)
        output += m_Material[i].numIndices;

    for (DWORD faceIndex = 0; faceIndex < faceCount; ++faceIndex) {
        DWORD* face = faces;
        const DWORD vertices = face[0];
        const DWORD* polygon = face + 1;
        for (DWORD corner = 2; corner < vertices; ++corner) {
            output[0] = static_cast<WORD>(polygon[0]);
            output[1] = static_cast<WORD>(polygon[corner - 1]);
            output[2] = static_cast<WORD>(polygon[corner]);
            output += 3;
            m_Material[materialIndex].numIndices += 3;
        }
        faces += vertices + 1;
    }
}

HRESULT CD3DFileObject::ComputeNormals() {
    if (m_pVertices == nullptr) return kFailure;
    D3DVECTOR* accumulated = new (std::nothrow) D3DVECTOR[m_dwNumVertices];
    if (accumulated == nullptr && m_dwNumVertices != 0) return kFailure;
    if (m_dwNumVertices != 0)
        std::memset(accumulated, 0, sizeof(D3DVECTOR) * m_dwNumVertices);

    for (DWORD index = 0; index + 2 < m_dwNumIndices; index += 3) {
        const WORD aIndex = m_pIndices[index];
        const WORD bIndex = m_pIndices[index + 1];
        const WORD cIndex = m_pIndices[index + 2];
        if (aIndex >= m_dwNumVertices || bIndex >= m_dwNumVertices ||
            cIndex >= m_dwNumVertices)
            continue;
        const D3DVERTEX& a = m_pVertices[aIndex];
        const D3DVERTEX& b = m_pVertices[bIndex];
        const D3DVERTEX& c = m_pVertices[cIndex];
        const float abx = b.x - a.x, aby = b.y - a.y, abz = b.z - a.z;
        const float acx = c.x - a.x, acy = c.y - a.y, acz = c.z - a.z;
        float nx = aby * acz - abz * acy;
        float ny = abz * acx - abx * acz;
        float nz = abx * acy - aby * acx;
        const float length = std::sqrt(nx * nx + ny * ny + nz * nz);
        // The original loader calls Normalize on every face cross product,
        // including a zero vector from a degenerate triangle. Preserve that
        // IEEE-754 division behavior for Windows reconstruction fidelity.
        nx /= length;
        ny /= length;
        nz /= length;
        accumulated[aIndex].x += nx;
        accumulated[aIndex].y += ny;
        accumulated[aIndex].z += nz;
        accumulated[bIndex].x += nx;
        accumulated[bIndex].y += ny;
        accumulated[bIndex].z += nz;
        accumulated[cIndex].x += nx;
        accumulated[cIndex].y += ny;
        accumulated[cIndex].z += nz;
    }

    for (DWORD i = 0; i < m_dwNumVertices; ++i) {
        D3DVECTOR& normal = accumulated[i];
        float length = std::sqrt(normal.x * normal.x + normal.y * normal.y + normal.z * normal.z);
        if (length < kNormalFallbackThreshold) {
            normal.x = 0.0f; normal.y = 0.0f; normal.z = 1.0f;
            length = 1.0f;
        }
        normal.x /= length; normal.y /= length; normal.z /= length;
        m_pVertices[i].nx = normal.x;
        m_pVertices[i].ny = normal.y;
        m_pVertices[i].nz = normal.z;
    }
    delete[] accumulated;
    return S_OK;
}

HRESULT CD3DFileObject::SetMeshGeometry(D3DVECTOR* vertexData,
                                       DWORD vertexCount,
                                       DWORD* faceData,
                                       DWORD faceCount) {
    m_dwNumVertices = vertexCount;
    m_pVertices = new (std::nothrow) D3DVERTEX[vertexCount];
    if (m_pVertices == nullptr && vertexCount != 0) return kFailure;
    for (DWORD i = 0; i < vertexCount; ++i) {
        std::memset(&m_pVertices[i], 0, sizeof(D3DVERTEX));
        m_pVertices[i].x = vertexData[i].x;
        m_pVertices[i].y = vertexData[i].y;
        m_pVertices[i].z = vertexData[i].z;
    }

    m_dwNumIndices = GetNumIndices(faceData, faceCount);
    m_pIndices = new (std::nothrow) WORD[m_dwNumIndices];
    if (m_pIndices == nullptr && m_dwNumIndices != 0) return kFailure;
    m_bHasMeshData = 1;
    return S_OK;
}

HRESULT CD3DFileObject::GetMeshGeometry(D3DVERTEX** vertices,
                                        DWORD* vertexCount,
                                        WORD** indices,
                                        DWORD* indexCount) {
    if (vertices != nullptr) *vertices = m_pVertices;
    if (vertexCount != nullptr) *vertexCount = m_dwNumVertices;
    if (indices != nullptr) *indices = m_pIndices;
    if (indexCount != nullptr) *indexCount = m_dwNumIndices;
    return S_OK;
}

int CD3DFileObject::EnumObjects(CD3DFileEnumCallback callback,
                                D3DMATRIX* matrix, void* context) {
    if (callback == nullptr || matrix == nullptr) return 0;
    if (callback(this, matrix, context) == 1) return 1;

    if (m_pChild != nullptr) {
        D3DMATRIX saved = *matrix;
        *matrix = (*matrix) * m_mat;
        if (m_pChild->EnumObjects(callback, matrix, context) == 1) {
            return 1;
        }
        *matrix = saved;
    }
    return m_pNext != nullptr ? m_pNext->EnumObjects(callback, matrix, context) : 0;
}

void CD3DFileObject::Render(IDirect3DDevice7* device, int alphaPass,
                            int useWhiteMaterial) {
    if (device == nullptr) return;
    if (m_bHasMeshData) {
        WORD* indices = m_pIndices;
        for (DWORD i = 0; i <= m_dwNumMaterials && i < 16; ++i) {
            const DWORD count = m_Material[i].numIndices;
            if (count == 0) continue;
            if (alphaPass == m_bHasAlpha) {
                device->SetMaterial(useWhiteMaterial ? &m_WhiteMaterial
                                                     : &m_Material[i].material);
                device->DrawIndexedPrimitive(
                    static_cast<D3DPRIMITIVETYPE>(kTriangleList),
                    kVertexFormatXYZNormalTexture, m_pVertices,
                    m_dwNumVertices, indices, count, kDrawWait);
            }
            indices += count;
        }
    } else if (m_pChild != nullptr) {
        D3DMATRIX prior{};
        D3DMATRIX combined{};
        device->GetTransform(static_cast<D3DTRANSFORMSTATETYPE>(kWorldTransform),
                             &prior);
        device->SetTransform(static_cast<D3DTRANSFORMSTATETYPE>(kWorldTransform),
                             &prior);
        combined = m_mat * prior;
        device->SetTransform(static_cast<D3DTRANSFORMSTATETYPE>(kWorldTransform),
                             &combined);
        m_pChild->Render(device, alphaPass, useWhiteMaterial);
        device->SetTransform(static_cast<D3DTRANSFORMSTATETYPE>(kWorldTransform),
                             &prior);
    }

    if (m_pNext != nullptr) m_pNext->Render(device, alphaPass, useWhiteMaterial);
}

char* CD3DFileObject::GetName() { return m_strName; }

CD3DFile::CD3DFile() : m_pRoot(nullptr), m_bUseWhiteMaterial(0) {}

CD3DFile::~CD3DFile() {
    delete m_pRoot;
    m_pRoot = nullptr;
}

HRESULT CD3DFile::GetMeshVertices(char* name, D3DVERTEX** vertices,
                                  DWORD* vertexCount) {
    CD3DFileObject* object = FindObject(name);
    return object != nullptr
        ? object->GetMeshGeometry(vertices, vertexCount, nullptr, nullptr)
        : kFailure;
}

HRESULT CD3DFile::GetMeshIndices(char* name, WORD** indices,
                                 DWORD* indexCount) {
    CD3DFileObject* object = FindObject(name);
    return object != nullptr
        ? object->GetMeshGeometry(nullptr, nullptr, indices, indexCount)
        : kFailure;
}

CD3DFileObject* CD3DFile::FindObject(char* name) {
    if (name == nullptr) return m_pRoot;
    FindMeshRecord record{name, nullptr};
    EnumObjects(FindMeshCB, nullptr, &record);
    return record.object;
}

void CD3DFile::EnumObjects(CD3DFileEnumCallback callback,
                           D3DMATRIX* matrix, void* context) {
    if (m_pRoot == nullptr || callback == nullptr) return;
    D3DMATRIX traversal{};
    if (matrix != nullptr) traversal = *matrix;
    else D3DUtil_SetIdentityMatrix(traversal);
    m_pRoot->EnumObjects(callback, &traversal, context);
}

void CD3DFile::Scale(D3DVECTOR scale) {
    EnumObjects(ScaleMeshCB, nullptr, &scale);
}

void CD3DFile::Shift(D3DVECTOR shift) {
    EnumObjects(ShiftMeshCB, nullptr, &shift);
}

void CD3DFile::Rotate(D3DVECTOR rotate) {
    RotateX(rotate.x);
    RotateY(rotate.y);
    RotateZ(rotate.z);
}

void CD3DFile::RotateX(float angle) { EnumObjects(RotateXMeshCB, nullptr, &angle); }
void CD3DFile::RotateY(float angle) { EnumObjects(RotateYMeshCB, nullptr, &angle); }
void CD3DFile::RotateZ(float angle) { EnumObjects(RotateZMeshCB, nullptr, &angle); }

void CD3DFile::GetBoxMin(D3DVECTOR& minimum) {
    minimum = MakeD3DVector(std::numeric_limits<float>::max(),
                        std::numeric_limits<float>::max(),
                        std::numeric_limits<float>::max());
    EnumObjects(GetBoxMinMeshCB, nullptr, &minimum);
}

void CD3DFile::GetBoxMax(D3DVECTOR& maximum) {
    maximum = MakeD3DVector(-std::numeric_limits<float>::max(),
                        -std::numeric_limits<float>::max(),
                        -std::numeric_limits<float>::max());
    EnumObjects(GetBoxMaxMeshCB, nullptr, &maximum);
}

HRESULT CD3DFile::LoadFromFile(char* filename) {
    delete m_pRoot;
    m_pRoot = nullptr;
    if (filename == nullptr) return kFailure;

    IDirectXFile* file = nullptr;
    if (FAILED(DirectXFileCreate(&file)) || file == nullptr) return kFailure;
    HRESULT hr = file->RegisterTemplates(
        const_cast<BYTE*>(kD3DXFileTemplates),
        static_cast<DWORD>(sizeof(kD3DXFileTemplates)));
    if (FAILED(hr)) { file->Release(); return kFailure; }

    IDirectXFileEnumObject* enumerator = nullptr;
    hr = file->CreateEnumObject(filename, DXFILELOAD_FROMFILE, &enumerator);
    if (FAILED(hr)) {
        std::string mediaPath = D3DUtil_GetDXSDKMediaPath();
        mediaPath += filename;
        hr = file->CreateEnumObject(const_cast<char*>(mediaPath.c_str()),
                                    DXFILELOAD_FROMFILE, &enumerator);
    }
    if (SUCCEEDED(hr) && enumerator != nullptr)
        hr = LoadFileObjects(enumerator, m_pRoot);
    if (enumerator != nullptr) enumerator->Release();
    file->Release();
    return hr;
}

HRESULT CD3DFile::LoadFromResource(WORD resourceId) {
    delete m_pRoot;
    m_pRoot = nullptr;

    IDirectXFile* file = nullptr;
    if (FAILED(DirectXFileCreate(&file)) || file == nullptr) return kFailure;
    HRESULT hr = file->RegisterTemplates(
        const_cast<BYTE*>(kD3DXFileTemplates),
        static_cast<DWORD>(sizeof(kD3DXFileTemplates)));
    if (FAILED(hr)) { file->Release(); return kFailure; }

    DXFILELOADRESOURCE source{};
    source.hModule = nullptr;
    source.lpName = MAKEINTRESOURCEA(resourceId);
    source.lpType = MAKEINTRESOURCEA(10);
    IDirectXFileEnumObject* enumerator = nullptr;
    hr = file->CreateEnumObject(&source, DXFILELOAD_FROMRESOURCE, &enumerator);
    if (SUCCEEDED(hr) && enumerator != nullptr)
        hr = LoadFileObjects(enumerator, m_pRoot);
    if (enumerator != nullptr) enumerator->Release();
    file->Release();
    return hr;
}

HRESULT CD3DFile::Render(IDirect3DDevice7* device) {
    if (device == nullptr) return kFailure;
    if (m_pRoot == nullptr) return S_OK;

    D3DMATERIAL7 savedMaterial{};
    DWORD savedAlpha = 0, savedSourceBlend = 0, savedDestinationBlend = 0;
    device->GetMaterial(&savedMaterial);
    device->GetRenderState(static_cast<D3DRENDERSTATETYPE>(27), &savedAlpha);
    device->GetRenderState(static_cast<D3DRENDERSTATETYPE>(19), &savedSourceBlend);
    device->GetRenderState(static_cast<D3DRENDERSTATETYPE>(20), &savedDestinationBlend);

    m_pRoot->Render(device, 0, m_bUseWhiteMaterial);
    device->SetRenderState(static_cast<D3DRENDERSTATETYPE>(27), 1);
    device->SetRenderState(static_cast<D3DRENDERSTATETYPE>(19), 5);
    device->SetRenderState(static_cast<D3DRENDERSTATETYPE>(20), 6);
    m_pRoot->Render(device, 1, m_bUseWhiteMaterial);

    device->SetRenderState(static_cast<D3DRENDERSTATETYPE>(27), savedAlpha);
    device->SetRenderState(static_cast<D3DRENDERSTATETYPE>(19), savedSourceBlend);
    device->SetRenderState(static_cast<D3DRENDERSTATETYPE>(20), savedDestinationBlend);
    device->SetMaterial(&savedMaterial);
    return S_OK;
}

void CD3DFile::UseWhiteMaterial(int enabled) { m_bUseWhiteMaterial = enabled; }

HRESULT ParseMaterial(IDirectXFileData* fileData, CD3DFileObject* mesh,
                     DWORD materialIndex) {
    DWORD size = 0;
    void* raw = nullptr;
    if (!GetObjectData(fileData, size, raw) || raw == nullptr || size < 0x2c)
        return kFailure;

    D3DMATERIAL7 material{};
    BYTE* destination = reinterpret_cast<BYTE*>(&material);
    const BYTE* source = static_cast<const BYTE*>(raw);
    std::memset(destination, 0, sizeof(material));
    std::memcpy(destination + 0x00, source + 0x00, 0x10);
    std::memcpy(destination + 0x10, source + 0x00, 0x10);
    std::memcpy(destination + 0x20, source + 0x14, 0x0c);
    std::memcpy(destination + 0x30, source + 0x20, 0x0c);
    std::memcpy(destination + 0x40, source + 0x10, 0x04);

    std::unique_ptr<char[]> name;
    DWORD nameSize = 0;
    GetObjectName(fileData, name, nameSize);
    mesh->SetMaterialData(materialIndex, &material, name.get());
    return S_OK;
}

HRESULT ParseMeshMaterialList(IDirectXFileData* fileData,
                              CD3DFileObject* mesh) {
    if (fileData == nullptr || mesh == nullptr) return kFailure;
    DWORD materialIndex = 0;
    for (;;) {
        IDirectXFileObject* childObject = nullptr;
        const HRESULT next = fileData->GetNextObject(&childObject);
        if (FAILED(next)) break;
        IDirectXFileData* childData = QueryDataObject(childObject);
        if (childData != nullptr) {
            const GUID* type = nullptr;
            if (GetObjectType(childData, type) && SameGuid(type, kMaterialGuid))
                ParseMaterial(childData, mesh, materialIndex++);
            childData->Release();
        }
        childObject->Release();
    }
    return S_OK;
}

HRESULT ParseMesh(IDirectXFileData* fileData, CD3DFileObject* parentFrame) {
    if (fileData == nullptr || parentFrame == nullptr) return kFailure;
    std::unique_ptr<char[]> name;
    DWORD nameSize = 0;
    if (!GetObjectName(fileData, name, nameSize)) return kFailure;

    DWORD size = 0;
    void* raw = nullptr;
    if (!GetObjectData(fileData, size, raw) || raw == nullptr || size < 8)
        return kFailure;
    const BYTE* bytes = static_cast<const BYTE*>(raw);
    DWORD vertexCount = 0;
    std::memcpy(&vertexCount, bytes, sizeof(vertexCount));
    const size_t vertexBytes = static_cast<size_t>(vertexCount) * sizeof(D3DVECTOR);
    if (vertexBytes > size - 4 || size - 4 - vertexBytes < 4) return kFailure;

    auto* vertices = reinterpret_cast<D3DVECTOR*>(const_cast<BYTE*>(bytes + 4));
    const BYTE* faceCountAddress = bytes + 4 + vertexBytes;
    DWORD faceCount = 0;
    std::memcpy(&faceCount, faceCountAddress, sizeof(faceCount));
    DWORD* faces = reinterpret_cast<DWORD*>(const_cast<BYTE*>(faceCountAddress + 4));
    const size_t faceBytes = static_cast<size_t>(size - 8 - vertexBytes);
    if (faceBytes < static_cast<size_t>(faceCount) * sizeof(DWORD)) return kFailure;

    CD3DFileObject* mesh = new (std::nothrow) CD3DFileObject(name.get());
    if (mesh == nullptr) return kFailure;
    HRESULT hr = mesh->SetMeshGeometry(vertices, vertexCount, faces, faceCount);
    if (FAILED(hr)) { delete mesh; return hr; }

    bool hasNormals = false;
    bool hasMaterialList = false;
    for (;;) {
        IDirectXFileObject* childObject = nullptr;
        const HRESULT next = fileData->GetNextObject(&childObject);
        if (FAILED(next)) break;
        IDirectXFileData* childData = QueryDataObject(childObject);
        if (childData != nullptr) {
            const GUID* type = nullptr;
            if (GetObjectType(childData, type)) {
                DWORD childSize = 0;
                void* childRaw = nullptr;
                if (SameGuid(type, kMeshMaterialListGuid)) {
                    ParseMeshMaterialList(childData, mesh);
                    hasMaterialList = true;
                    if (GetObjectData(childData, childSize, childRaw) &&
                        childRaw != nullptr && childSize >= 8)
                        ApplyFaceMaterials(mesh, faces, faceCount,
                                           static_cast<const DWORD*>(childRaw),
                                           childSize);
                } else if (SameGuid(type, kMeshNormalsGuid) &&
                           GetObjectData(childData, childSize, childRaw) &&
                           childRaw != nullptr && childSize >= 4) {
                    const DWORD normalCount = *static_cast<const DWORD*>(childRaw);
                    if (normalCount == vertexCount &&
                        childSize >= 4 + normalCount * sizeof(D3DVECTOR)) {
                        mesh->SetNormals(reinterpret_cast<D3DVECTOR*>(
                            static_cast<BYTE*>(childRaw) + 4));
                        hasNormals = true;
                    }
                } else if (SameGuid(type, kMeshTextureCoordsGuid) &&
                           GetObjectData(childData, childSize, childRaw) &&
                           childRaw != nullptr && childSize >= 4) {
                    const DWORD coordinateCount = *static_cast<const DWORD*>(childRaw);
                    if (coordinateCount == vertexCount &&
                        childSize >= 4 + coordinateCount * 2 * sizeof(float))
                        mesh->SetTextureCoords(reinterpret_cast<float*>(
                            static_cast<BYTE*>(childRaw) + 4));
                }
            }
            childData->Release();
        }
        childObject->Release();
    }

    if (!hasMaterialList) mesh->AddFace(0, faces, faceCount);
    if (!hasNormals) mesh->ComputeNormals();
    parentFrame->AddChild(mesh);
    return S_OK;
}

HRESULT ParseFrame(IDirectXFileData* fileData,
                   CD3DFileObject* parentFrame) {
    if (fileData == nullptr || parentFrame == nullptr) return kFailure;
    std::unique_ptr<char[]> name;
    DWORD nameSize = 0;
    if (!GetObjectName(fileData, name, nameSize)) return kFailure;
    CD3DFileObject* frame = new (std::nothrow) CD3DFileObject(name.get());
    if (frame == nullptr) return kFailure;

    for (;;) {
        IDirectXFileObject* childObject = nullptr;
        const HRESULT next = fileData->GetNextObject(&childObject);
        if (FAILED(next)) break;
        IDirectXFileData* childData = QueryDataObject(childObject);
        if (childData != nullptr) {
            const GUID* type = nullptr;
            if (GetObjectType(childData, type)) {
                if (SameGuid(type, kFrameGuid)) {
                    ParseFrame(childData, frame);
                } else if (SameGuid(type, kMeshGuid)) {
                    ParseMesh(childData, frame);
                } else if (SameGuid(type, kFrameTransformMatrixGuid)) {
                    DWORD size = 0;
                    void* raw = nullptr;
                    if (!GetObjectData(childData, size, raw)) {
                        // The original ParseFrame destroys the partially built
                        // frame and returns S_OK when this GetData call fails.
                        delete frame;
                        return S_OK;
                    }
                    if (raw != nullptr && size == sizeof(D3DMATRIX)) {
                        D3DMATRIX matrix{};
                        std::memcpy(&matrix, raw, sizeof(matrix));
                        float* values = reinterpret_cast<float*>(&matrix);
                        values[2] *= kUnitScale;
                        values[8] *= kUnitScale;
                        values[6] *= kUnitScale;
                        values[9] *= kUnitScale;
                        values[14] *= kUnitScale;
                        frame->SetMatrix(&matrix);
                    }
                }
            }
            childData->Release();
        }
        childObject->Release();
    }

    parentFrame->AddChild(frame);
    return S_OK;
}

int ScaleMeshCB(CD3DFileObject* object, D3DMATRIX*, void* context) {
    D3DVERTEX* vertices = nullptr;
    DWORD count = 0;
    if (object == nullptr || context == nullptr ||
        FAILED(object->GetMeshGeometry(&vertices, &count, nullptr, nullptr))) return 0;
    const D3DVECTOR& scale = *static_cast<const D3DVECTOR*>(context);
    for (DWORD i = 0; i < count; ++i) {
        vertices[i].x *= scale.x;
        vertices[i].y *= scale.y;
        vertices[i].z *= scale.z;
    }
    return 0;
}

int ShiftMeshCB(CD3DFileObject* object, D3DMATRIX*, void* context) {
    D3DVERTEX* vertices = nullptr;
    DWORD count = 0;
    if (object == nullptr || context == nullptr ||
        FAILED(object->GetMeshGeometry(&vertices, &count, nullptr, nullptr))) return 0;
    const D3DVECTOR& shift = *static_cast<const D3DVECTOR*>(context);
    for (DWORD i = 0; i < count; ++i) {
        vertices[i].x += shift.x;
        vertices[i].y += shift.y;
        vertices[i].z += shift.z;
    }
    return 0;
}

int RotateXMeshCB(CD3DFileObject* object, D3DMATRIX*, void* context) {
    D3DMATRIX rotation{};
    D3DUtil_SetRotateXMatrix(rotation, *static_cast<float*>(context));
    TransformMeshVertices(object, rotation);
    return 0;
}

int RotateYMeshCB(CD3DFileObject* object, D3DMATRIX*, void* context) {
    D3DMATRIX rotation{};
    D3DUtil_SetRotateYMatrix(rotation, *static_cast<float*>(context));
    TransformMeshVertices(object, rotation);
    return 0;
}

int RotateZMeshCB(CD3DFileObject* object, D3DMATRIX*, void* context) {
    D3DMATRIX rotation{};
    D3DUtil_SetRotateZMatrix(rotation, *static_cast<float*>(context));
    TransformMeshVertices(object, rotation);
    return 0;
}

int GetBoxMinMeshCB(CD3DFileObject* object, D3DMATRIX* matrix,
                    void* context) {
    D3DVERTEX* vertices = nullptr;
    DWORD count = 0;
    if (object == nullptr || matrix == nullptr || context == nullptr ||
        FAILED(object->GetMeshGeometry(&vertices, &count, nullptr, nullptr))) return 0;
    D3DVECTOR& minimum = *static_cast<D3DVECTOR*>(context);
    for (DWORD i = 0; i < count; ++i) {
        D3DVECTOR source = MakeD3DVector(vertices[i].x, vertices[i].y, vertices[i].z);
        D3DVECTOR transformed;
        if (SUCCEEDED(D3DMath_VectorMatrixMultiply(transformed, source, *matrix))) {
            minimum.x = std::min(minimum.x, transformed.x);
            minimum.y = std::min(minimum.y, transformed.y);
            minimum.z = std::min(minimum.z, transformed.z);
        }
    }
    return 0;
}

int GetBoxMaxMeshCB(CD3DFileObject* object, D3DMATRIX* matrix,
                    void* context) {
    D3DVERTEX* vertices = nullptr;
    DWORD count = 0;
    if (object == nullptr || matrix == nullptr || context == nullptr ||
        FAILED(object->GetMeshGeometry(&vertices, &count, nullptr, nullptr))) return 0;
    D3DVECTOR& maximum = *static_cast<D3DVECTOR*>(context);
    for (DWORD i = 0; i < count; ++i) {
        D3DVECTOR source = MakeD3DVector(vertices[i].x, vertices[i].y, vertices[i].z);
        D3DVECTOR transformed;
        if (SUCCEEDED(D3DMath_VectorMatrixMultiply(transformed, source, *matrix))) {
            maximum.x = std::max(maximum.x, transformed.x);
            maximum.y = std::max(maximum.y, transformed.y);
            maximum.z = std::max(maximum.z, transformed.z);
        }
    }
    return 0;
}

int FindMeshCB(CD3DFileObject* object, D3DMATRIX*, void* context) {
    if (object == nullptr || context == nullptr) return 0;
    FindMeshRecord& record = *static_cast<FindMeshRecord*>(context);
    if (!EqualNameIgnoreCase(record.name, object->GetName())) return 0;
    record.object = object;
    return 1;
}

_D3DMATRIX operator*(const _D3DMATRIX& left, const _D3DMATRIX& right) {
    _D3DMATRIX result{};
    for (int row = 0; row < 4; ++row) {
        for (int column = 0; column < 4; ++column) {
            float value = 0.0f;
            for (int inner = 0; inner < 4; ++inner)
                value += MatrixValue(left, row, inner) *
                         MatrixValue(right, inner, column);
            MatrixValue(result, row, column) = value;
        }
    }
    return result;
}

