#pragma once
#include "recovered_application.hpp"
#include "recovered_input_types.hpp"
#include "recovered_map.hpp"
// Partial link declarations. Unrecovered service methods remain declarations
// only; reconstructed input methods use the layout recovered from the PDB.
class JModel;
class JStringList;
class CD3DFile;
class CD3DFileObject;
class CollisionModel3D;
#define SERVICE_STORAGE(NAME, BYTES) private: unsigned char unrecovered_fields[BYTES]
class JDInput {
#ifdef MAGEBROS_ANALYSIS_TEST
    friend struct InputTestAccess;
#endif
    friend BOOL CALLBACK EnumJoysticksCallback(const DIDEVICEINSTANCEA*, void*);
public:
    explicit JDInput(HWND);
    virtual ~JDInput();
    int Create();
    void Destroy();
    void UpdateInputState();
    void SetAcquireKeyboard(BOOL);
    int GetKeyboardState(int keyNo);
    int GetKeyboardPressed(int keyNo);
    int GetKeyboardReleased(int keyNo);
    void GetKeyboardBuffer(class JString& inputText);
    void ClearKeyboardBuffer();
    void SetAcquireJoystick(BOOL);
    int GetJoyButtonState(int joyNo, int buttonNo);
    int GetJoyButtonPressed(int joyNo, int buttonNo);
    int GetJoyButtonReleased(int joyNo, int buttonNo);
    int GetJoyDirState(int joyNo, int joyDir);
    int GetJoyDirPressed(int joyNo, int joyDir);
    int GetJoyDirReleased(int joyNo, int joyDir);
    float GetJoyDirValueX(int joyNo);
    float GetJoyDirValueY(int joyNo);
protected:
    int _CreateKeyboard();
    int _CreateJoystick();
    int _GetJoyDirStatePrev(int joyNo, int joyDir);
private:
    HWND hWind;
    IDirectInput7A* lpInput;
    IDirectInputDevice7A* lpKeyboard;
    IDirectInputDevice7A* lpJoystick[4];
    JINPUTSTATE inputState1;
    JINPUTSTATE inputState2;
    int acquireKeyboard;
    int acquireJoystick;
};
class JMidiList {
public:
    explicit JMidiList(HWND);
    virtual ~JMidiList();
    void Append(const char*);
    void Play(int index);
    void Pause();
    void Resume();
    void Replay();
    void Stop();
    void SetVolume(int percent);
private:
    HWND hWind;
    int paused;
    int currentMidiIndex;
    JStringList* midiFileList;
};
class JSound {
public:
    JSound(IDirectSound*, char*, WORD, DWORD);
    JSound(IDirectSound*, WORD, DWORD);
    virtual ~JSound();
    void SetVolume(float);
    void SetPanFactor(float);
    WORD GetResId() const;
    void PlayMono(int looping);
    void PlayStereo(int looping);
    void Stop();
protected:
    void CreateWaveData(WORD);
    void CreateWaveData(char*);
    void CreateDSBuffer();
    void FillDSBuffer();
private:
    IDirectSound* lpDSound;
    WORD resId;
    DWORD count;
    DWORD waveLength;
    BYTE* waveData;
    DWORD playIndex;
    float volume;
    float panFactor;
    JBaseList bufferList;
};
class JSoundList {
public:
    explicit JSoundList(HWND);
    virtual ~JSoundList();
    int Create();
    void CreateSound(char*, WORD, DWORD);
    void CreateSound(WORD, DWORD);
    void PlayMono(WORD, float, int);
    void PlayStereo(WORD, float, float, int);
    void Stop(WORD);
    void StopAll();
protected:
    int GetNullIndex() const;
    int FindIndexOfResId(WORD) const;
private:
    HWND hWind;
    IDirectSound* lpDSound;
    JSound* soundArray[50];
};
class JSurface {
public:
    JSurface(CD3DApplication*, WORD, int);
    virtual ~JSurface();
    WORD GetResID() const;
    IDirectDrawSurface7* GetDDSurface() const;
    int GetWidth() const;
    int GetHeight() const;
    int UseColorKey() const;
    void SetColorKey(DWORD);
    int Restore();
    void Invalidate();
protected:
    void _Create();
private:
    CD3DApplication* app;
    WORD resId;
    IDirectDrawSurface7* lpSurface;
    int width;
    int height;
    int useColorKey;
    DWORD colorKey;
};
class JSurfaceList {
public:
    explicit JSurfaceList(CD3DApplication*);
    virtual ~JSurfaceList();
    int CreateSurface(WORD, int);
    void DestroySurface(WORD);
    void DestroyAllSurfaces();
    JSurface* GetByResId(WORD) const;
    JSurface* GetByIndex(DWORD) const;
    int RestoreAllSurfaces();
    void InvalidateAllSurfaces();
protected:
    int FindIndexOfResId(WORD) const;
private:
    CD3DApplication* app;
    JBaseList* list;
};
class XStatusDisplay {
public: explicit XStatusDisplay(XApplication*); virtual ~XStatusDisplay();
SERVICE_STORAGE(XStatusDisplay, 124);
};
#undef SERVICE_STORAGE

// Direct3D texture container reconstructed from the matching PDB. The virtual
// destructor occupies the first pointer-sized field on x86, as in the binary.
class TextureContainer {
public:
    TextureContainer(WORD resId, DWORD dwStage, DWORD dwFlags);
    virtual ~TextureContainer();
    HRESULT LoadImageData();
    HRESULT Restore(IDirect3DDevice7* pd3dDevice);
    HRESULT CopyBitmapToSurface();
    HRESULT CopyRGBADataToSurface();

    TextureContainer* m_pNext;
    WORD m_wResId;
    DWORD m_dwWidth;
    DWORD m_dwHeight;
    DWORD m_dwStage;
    DWORD m_dwBPP;
    DWORD m_dwFlags;
    int m_bHasAlpha;
    IDirectDrawSurface7* m_pddsSurface;
    HBITMAP m_hbmBitmap;
    DWORD* m_pRGBAData;
};

class CD3DTextureManager {
public:
    CD3DTextureManager();
    ~CD3DTextureManager();
};

int PlayMidi(HWND, const char*);
int PauseMidi();
int ResumeMidi(HWND);
int StopMidi();
int ReplayMidi(HWND);

void LoadRegisterInfo(const char*);
void SaveRegisterInfo(const char*);
IDirectDrawSurface7* DDLoadBitmap(IDirectDraw7*, const char*, int&, int&);
HRESULT DDCopyBitmap(IDirectDrawSurface7*, HBITMAP, int, int, int, int);
DWORD DDColorMatch(IDirectDrawSurface7*, DWORD);
HRESULT DDSetColorKey(IDirectDrawSurface7*, DWORD);
void D3DUtil_InitSurfaceDesc(DDSURFACEDESC2&, DWORD, DWORD);
IDirectDrawSurface7* D3DTextr_GetSurface(WORD);
HRESULT D3DTextr_Invalidate(WORD);
HRESULT D3DTextr_Restore(WORD, IDirect3DDevice7*);
HRESULT D3DTextr_InvalidateAllTextures();
HRESULT D3DTextr_RestoreAllTextures(IDirect3DDevice7*);
HRESULT D3DTextr_CreateTextureFromResource(WORD, DWORD, DWORD);
HRESULT D3DTextr_CreateEmptyTexture(WORD, DWORD, DWORD, DWORD, DWORD);
HRESULT D3DTextr_DestroyTexture(WORD);
TextureContainer* FindTexture(WORD);
HRESULT CALLBACK TextureSearchCallback(DDPIXELFORMAT*, void*);
const char* D3DUtil_GetDXSDKMediaPath();
void D3DUtil_InitMaterial(D3DMATERIAL7&, float, float, float, float);
void D3DUtil_InitLight(D3DLIGHT7&, D3DLIGHTTYPE, float, float, float);
HRESULT D3DUtil_SetViewMatrix(D3DMATRIX&, D3DVECTOR&, D3DVECTOR&, D3DVECTOR&);
HRESULT D3DUtil_SetProjectionMatrix(D3DMATRIX&, float, float, float, float);
void D3DUtil_SetRotateXMatrix(D3DMATRIX&, float);
void D3DUtil_SetRotateYMatrix(D3DMATRIX&, float);
void D3DUtil_SetRotateZMatrix(D3DMATRIX&, float);
void D3DUtil_SetRotationMatrix(D3DMATRIX&, D3DVECTOR&, float);
void D3DUtil_InitLight(D3DLIGHT7&, D3DLIGHTTYPE, float, float, float, float, float);
void D3DUtil_SetIdentityMatrix(D3DMATRIX&);
HRESULT _DbgOut(char*, DWORD, HRESULT, char*);
D3DVECTOR operator*(float, const D3DVECTOR&);
D3DVECTOR operator+(const D3DVECTOR&, const D3DVECTOR&);
D3DVECTOR operator-(const D3DVECTOR&, const D3DVECTOR&);
D3DVECTOR operator/(const D3DVECTOR&, float);
float DotProduct(const D3DVECTOR&, const D3DVECTOR&);
float ExactDistance(const D3DVECTOR&, const D3DVECTOR&);
float SquareMagnitude(const D3DVECTOR&);
float Magnitude(const D3DVECTOR&);
D3DVECTOR Normalize(const D3DVECTOR&);
void D3DMath_MatrixMultiply(D3DMATRIX&, D3DMATRIX&, D3DMATRIX&);
HRESULT D3DMath_MatrixInvert(D3DMATRIX&, D3DMATRIX&);
HRESULT D3DMath_VectorMatrixMultiply(D3DVECTOR&, D3DVECTOR&, D3DMATRIX&);
HRESULT D3DMath_VertexMatrixMultiply(D3DVERTEX&, D3DVERTEX&, D3DMATRIX&);
void D3DMath_QuaternionFromRotation(float&, float&, float&, float&, D3DVECTOR&, float);
void D3DMath_RotationFromQuaternion(D3DVECTOR&, float&, float, float, float, float);
void D3DMath_QuaternionFromAngles(float&, float&, float&, float&, float, float, float);
void D3DMath_QuaternionMultiply(float&, float&, float&, float&,
                                float, float, float, float,
                                float, float, float, float);
void D3DMath_MatrixFromQuaternion(D3DMATRIX&, float, float, float, float);
void D3DMath_QuaternionFromMatrix(float&, float&, float&, float&, D3DMATRIX&);
void D3DMath_QuaternionSlerp(float&, float&, float&, float&,
                             float, float, float, float,
                             float, float, float, float, float);
HRESULT D3DEnum_SelectDefaultDevice(D3DEnum_DeviceInfo**, DWORD);
HRESULT D3DEnum_EnumerateDevices(HRESULT (*)(DDCAPS*,D3DDEVICEDESC7*));
HRESULT D3DEnum_UserChangeDeviceOnDesktop(D3DEnum_DeviceInfo**);
LRESULT CALLBACK WndProc(HWND,UINT,WPARAM,LPARAM);
HRESULT CALLBACK EnumZBufferFormatsCallback(DDPIXELFORMAT*,void*);
extern CD3DApplication* recovered_application_instance; // original storage VA 0x004d09f8

#if defined(_M_IX86) || (defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ == 4)
static_assert(sizeof(JDInput)==1192, "PDB JDInput");
static_assert(sizeof(JMidiList)==20, "PDB JMidiList");
static_assert(sizeof(JSound)==48, "PDB JSound");
static_assert(sizeof(JSoundList)==212, "PDB JSoundList");
static_assert(sizeof(JSurface)==32, "PDB JSurface");
static_assert(sizeof(JSurfaceList)==12, "PDB JSurfaceList");
static_assert(sizeof(TextureContainer)==48, "PDB TextureContainer");
static_assert(sizeof(CD3DTextureManager)==1, "PDB CD3DTextureManager");
static_assert(sizeof(XStatusDisplay)==128, "PDB XStatusDisplay");
#endif

// Partial declarations with exact PDB layouts used by JObject3DX. Methods
// owned by other original modules remain declarations until those modules are recovered.
class CD3DFile {
public:
    CD3DFile();
    ~CD3DFile();
    HRESULT LoadFromResource(WORD);
    void Scale(D3DVECTOR);
    void Rotate(D3DVECTOR);
    CD3DFileObject* FindObject(char*);
    void GetBoxMin(D3DVECTOR&);
    void GetBoxMax(D3DVECTOR&);
    HRESULT Render(IDirect3DDevice7*);
    void UseWhiteMaterial(int);
private:
    CD3DFileObject* m_pRoot;
    int m_bUseWhiteMaterial;
};

class CD3DFileObject {
private:
    char m_strName[80];
    CD3DFileObject* m_pNext;
    CD3DFileObject* m_pChild;
    BYTE opaque_mid[0xa10];
public:
    CD3DFileObject* GetChild();
    DWORD m_dwNumVertices;
    D3DVERTEX* m_pVertices;
    DWORD m_dwNumIndices;
    WORD* m_pIndices;
};

class CollisionModel3D {
public:
    virtual ~CollisionModel3D();
    virtual void setTriangleNumber(int) = 0;
    virtual void addTriangle(float*, float*, float*) = 0;
    virtual void addTriangle(float, float, float, float, float, float,
                             float, float, float) = 0;
    virtual void finalize() = 0;
    virtual void setTransform(float*) = 0;
    virtual bool collision(CollisionModel3D*, int, int, float*) = 0;
    virtual bool rayCollision(float*, float*, bool, float, float) = 0;
    virtual bool sphereCollision(float*, float) = 0;
    virtual bool getCollidingTriangles(int&, int&) = 0;
    virtual bool getCollidingTriangles(float*, float*, bool) = 0;
    virtual bool getCollisionPoint(float*, bool) = 0;
};

class JModel {
public:
    explicit JModel(WORD);
    virtual ~JModel();
    const WORD& GetResId() const;
    CD3DFile* GetMesh() const;
private:
    WORD resId;
    WORD reserved;
    CD3DFile* mesh;
};

class JModelList {
public:
    explicit JModelList(CD3DApplication*);
    virtual ~JModelList();
    const D3DVECTOR& GetInitScale() const;
    const D3DVECTOR& GetInitRotate() const;
    void SetInitScale(const D3DVECTOR&);
    void SetInitRotate(const D3DVECTOR&);
    JModel* CreateModel(WORD);
    JModel* GetModel(WORD) const;
    DWORD Count() const;
    void Remove(WORD);
    void Empty();
    CD3DApplication* app;
private:
    JBaseList* list;
    D3DVECTOR initScale;
    D3DVECTOR initRotate;
};

class JObject3DX {
public:
    JObject3DX(JModelList*, WORD);
    virtual ~JObject3DX();
    const D3DVECTOR& GetPos() const;
    const D3DVECTOR& GetScale() const;
    const float& GetRoll() const;
    const float& GetPitch() const;
    const float& GetYaw() const;
    void SetPos(const D3DVECTOR&);
    void SetScale(const D3DVECTOR&);
    void SetRoll(float);
    void SetPitch(float);
    void SetYaw(float);
    void AppendFrame(WORD);
    void SetCurrentFrame(int);
    void SetCollisionModel(WORD);
    int CheckCollision(const JObject3DX&) const;
    int CheckCollision_Sphere(const D3DVECTOR&, const float&) const;
    void FindBoundaryBox(D3DVECTOR&, D3DVECTOR&);
    void UseFlatShade(int);
    void UseWhiteMaterial(int);
    void UpdateWorldMatrix();
    void Render();
protected:
    void _SetRenderState();
    void _ResetRenderState();
private:
    JModelList* modelList;
    D3DVECTOR pos;
    D3DVECTOR scale;
    float roll;
    float yaw;
    float pitch;
    D3DMATRIX shiftMatrix;
    D3DMATRIX scaleMatrix;
    D3DMATRIX rollMatrix;
    D3DMATRIX pitchMatrix;
    D3DMATRIX yawMatrix;
    D3DMATRIX worldMatrix;
    D3DMATRIX identMatrix;
    int currentFrame;
    int useWhiteMaterial;
    int useFlatShade;
    DWORD stateShadeMode;
    JModel* pModelArray[16];
    JModel* pColModel;
    CollisionModel3D* collisionModel;
};

CollisionModel3D* newCollisionModel3D(bool);
void D3DUtil_SetScaleMatrix(D3DMATRIX&, float, float, float);
void D3DUtil_SetTranslateMatrix(D3DMATRIX&, float, float, float);

#if defined(_M_IX86) || (defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ == 4)
static_assert(sizeof(CD3DFile)==8, "PDB CD3DFile");
static_assert(sizeof(CD3DFileObject)==2680, "PDB CD3DFileObject");
static_assert(sizeof(CollisionModel3D)==4, "PDB CollisionModel3D");
static_assert(sizeof(JModel)==12, "PDB JModel");
static_assert(sizeof(JModelList)==36, "PDB JModelList");
static_assert(sizeof(JObject3DX)==580, "PDB JObject3DX");
#endif

void D3DEnum_FreeResources();
void D3DEnum_GetDevices(D3DEnum_DeviceInfo**,DWORD*);
HRESULT D3DEnum_UserChangeDevice(D3DEnum_DeviceInfo**);
INT_PTR CALLBACK AboutProc(HWND,UINT,WPARAM,LPARAM);
INT_PTR CALLBACK ChangeDeviceProc(HWND,UINT,WPARAM,LPARAM);
void UpdateDialogControls(HWND,D3DEnum_DeviceInfo*);
char ConvertKeyCodeToAscii(DWORD keyCode);
BOOL CALLBACK EnumJoysticksCallback(const DIDEVICEINSTANCEA*, void*);
int CheckButtonPressed(JDInput*);
int CheckUpPressed(JDInput*);
int CheckDownPressed(JDInput*);
int CheckLeftPressed(JDInput*);
int CheckRightPressed(JDInput*);
int RegInfo_GetDisableJoystick();
