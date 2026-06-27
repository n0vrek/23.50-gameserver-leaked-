#pragma once
#include "../framework.h"

class FFrame;

namespace Funcs {
	static inline auto StaticFindObject = (SDK::UObject* (*)(SDK::UClass*, SDK::UObject*, const wchar_t*, bool)) (uint64_t(GetModuleHandle(0)) + 0x4795C44);
	static inline auto StaticLoadObject = (SDK::UObject* (*)(SDK::UClass*, SDK::UObject*, const TCHAR*, const TCHAR*, uint32_t, SDK::UObject*, bool)) (uint64_t(GetModuleHandle(0)) + 0x104712C);
};

class FOutputDevice
{
public:
	bool bSuppressEventTag;
	bool bAutoEmitLineTerminator;
	uint8_t _Padding1[0x6];
};

//
struct FOutParmRec
{
	FProperty* Property;
	uint8*      PropAddr;
	FOutParmRec* NextOutParm;
};

//
typedef uint16 CodeSkipSizeType;

typedef TArray<CodeSkipSizeType> FlowStackType;

class FFrame : public FOutputDevice
{
public:
	void** VTable;
	UFunction* Node;
	UObject* Object;
	uint8* Code;
	uint8* Locals;
	FProperty* MostRecentProperty;
	uint8* MostRecentPropertyAddress;
	uint8* MostRecentPropertyContainer;
	FlowStackType FlowStack;
	FFrame* PreviousFrame;
	FOutParmRec* OutParms;
	FField* PropertyChainForCompiledIn;
	UFunction* CurrentNativeFunction;

public:
	void StepCompiledIn(void* const Result, bool ForceExplicitProp = false)
	{
		if (Code && !ForceExplicitProp)
		{
			((void (*)(FFrame*, UObject*, void* const))(Memcury::Scanner::FindPattern("48 8B 41 20 4C 8B D2 48 8B D1 44 0F B6 08 48 FF").Get()))(this, Object, Result); 
		}
		else
		{
			FField* _Prop = PropertyChainForCompiledIn;
       
			if (_Prop == nullptr)
			{
				return; 
			}
       
			PropertyChainForCompiledIn = _Prop->Next;
			((void (*)(FFrame*, void* const, FField*))(Memcury::Scanner::FindPattern("41 8B 40 ? 4D 8B C8").Get()))(this, Result, _Prop);
		}
	}
    
	template <typename T>
	T &StepCompiledInRef()
	{
		T TempVal{};
		MostRecentPropertyAddress = nullptr;

		if (Code)
		{
			((void (*)(FFrame*, UObject*, void* const))(Memcury::Scanner::FindPattern("48 8B 41 20 4C 8B D2 48 8B D1 44 0F B6 08 48 FF").Get()))(this, Object, &TempVal); 
		}
		else
		{
			FField *_Prop = PropertyChainForCompiledIn;
			PropertyChainForCompiledIn = _Prop->Next;
			((void (*)(FFrame*, void* const, FField*))(Memcury::Scanner::FindPattern("41 8B 40 ? 4D 8B C8").Get()))(this, &TempVal, _Prop);
		}

		return MostRecentPropertyAddress ? *(T *)MostRecentPropertyAddress : TempVal;
	}
    
	void IncrementCode()
	{
		Code = (uint8_t*)(__int64(Code) + (bool)Code);
	}
};

// from magma's gs i cba bro
inline void sinCos(float* ScalarSin, float* ScalarCos, float Value)
{
	float quotient = (0.31830988618f * 0.5f) * Value;
	if (Value >= 0.0f)
	{
		quotient = (float)((int)(quotient + 0.5f));
	}
	else
	{
		quotient = (float)((int)(quotient - 0.5f));
	}
	float y = Value - (2.0f * 3.1415926535897932f) * quotient;

	float sign;
	if (y > 1.57079632679f)
	{
		y = 3.1415926535897932f - y;
		sign = -1.0f;
	}
	else if (y < -1.57079632679f)
	{
		y = -3.1415926535897932f - y;
		sign = -1.0f;
	}
	else
	{
		sign = +1.0f;
	}

	float y2 = y * y;

	*ScalarSin = (((((-2.3889859e-08f * y2 + 2.7525562e-06f) * y2 - 0.00019840874f) * y2 + 0.0083333310f) * y2 - 0.16666667f) * y2 + 1.0f) * y;

	float p = ((((-2.6051615e-07f * y2 + 2.4760495e-05f) * y2 - 0.0013888378f) * y2 + 0.041666638f) * y2 - 0.5f) * y2 + 1.0f;
	*ScalarCos = sign * p;
}
// from magma's gs i cba bro

inline FQuat FRotToQuat(FRotator Rot)
{
	const float DEG_TO_RAD = 3.1415926535897932f / (180.f);
	const float DIVIDE_BY_2 = DEG_TO_RAD / 2.f;
	float SP, SY, SR;
	float CP, CY, CR;

	sinCos(&SP, &CP, Rot.Pitch * DIVIDE_BY_2);
	sinCos(&SY, &CY, Rot.Yaw * DIVIDE_BY_2);
	sinCos(&SR, &CR, Rot.Roll * DIVIDE_BY_2);

	FQuat RotationQuat;
	RotationQuat.X = CR * SP * SY - SR * CP * CY;
	RotationQuat.Y = -CR * SP * CY - SR * CP * SY;
	RotationQuat.Z = CR * CP * SY - SR * SP * CY;
	RotationQuat.W = CR * CP * CY + SR * SP * SY;

	return RotationQuat;
}

namespace Runtime
{
	__forceinline float ScalableFloat(FScalableFloat& Float, float LookupValue)
	{
		if (!Float.Curve.CurveTable) return Float.Value;
		float O;
		UDataTableFunctionLibrary::EvaluateCurveTableRow(Float.Curve.CurveTable, Float.Curve.RowName, LookupValue, nullptr, &O, FString());
		return O;
	}
	
	static uint32_t GetFunctionIdx(UFunction* Function)
	{
		uint32_t Idx = 0;
		if (!Function)
			return Idx;
		uint64_t ExecFunctionAddress = reinterpret_cast<uint64_t>(Function->ExecFunction);

		Memcury::Scanner Scanner(ExecFunctionAddress);

		std::string FuncName = Function->GetName() + "_Validate";
	
		std::vector<BYTE> BytesToScanFor = { 0xFF, 0x90 };
		Scanner.ScanFor(BytesToScanFor, true, Memcury::Scanner::FindStringRef(
			std::wstring(FuncName.begin(), FuncName.end())
		).Get() != 0);
		
		if (Scanner.Get() == 0)
			return Idx;

		Scanner.AbsoluteOffset(2);

		Idx = *Scanner.GetAs<uint32_t*>();

		Idx = (Idx / 8);

		return Idx;
	}

	__forceinline TArray<AActor*> GetAll(UClass* Class)
	{
		TArray<AActor*> ret;
		UGameplayStatics::GetAllActorsOfClass(UWorld::GetWorld(), Class, &ret);
		return ret;
	}

	template <typename _At = AActor>
	__forceinline static TArray<_At*> GetAll(UClass* Class)
	{
		return GetAll(Class);
	}

	template <typename _At = AActor>
	__forceinline static TArray<_At*> GetAll()
	{
		TArray<_At*> Result;
		for (AActor* Actor : GetAll(AActor::StaticClass()))
		{
			if (auto CastedActor = Actor->Cast<_At>())
			{
				Result.Add(CastedActor);
			}
		}
		return Result;
	}
	
	
	__forceinline AActor* SpawnActor(UClass* Class, FTransform& Transform, AActor* Owner)
	{
		return UGameplayStatics::FinishSpawningActor(UGameplayStatics::BeginDeferredActorSpawnFromClass(UWorld::GetWorld(), Class, Transform, ESpawnActorCollisionHandlingMethod::AlwaysSpawn, Owner), Transform);
	}

	__forceinline AActor* SpawnActor(UClass* Class, FVector& Loc, FRotator& Rot, AActor* Owner)
	{
		FTransform Transform(Loc, FRotToQuat(Rot));
		return UGameplayStatics::FinishSpawningActor(UGameplayStatics::BeginDeferredActorSpawnFromClass(UWorld::GetWorld(), Class, Transform, ESpawnActorCollisionHandlingMethod::AlwaysSpawn, Owner), Transform);
	}

	template <typename T>
  static T* SpawnActor(UClass* Class, FVector Loc, FRotator Rot = {}, AActor* Owner = nullptr)
	{
		return (T*)SpawnActor(Class, Loc, Rot, Owner);
	}

	template <typename T>
	static T* SpawnActor(UClass* Class, FTransform& Transform, AActor* Owner = nullptr)
	{
		return (T*)SpawnActor(Class, Transform, Owner);
	}

	template <typename T>
	static T* SpawnActor(FVector Loc, FRotator Rot = {}, AActor* Owner = nullptr)
	{
		return (T*)SpawnActor(T::StaticClass(), Loc, Rot, Owner);
	}

	template <typename T>
	static T* SpawnActor(FTransform& Transform, AActor* Owner = nullptr)
	{
		return (T*)SpawnActor(T::StaticClass(), Transform, Owner);
	}

	static void VFTHook(void** vft, int idx, void* newFunc, void** original = nullptr)
	{
		if (original)
		{
			*original = vft[idx];
		}

		DWORD dwProt;
		VirtualProtect(&vft[idx], sizeof(void*), PAGE_EXECUTE_READWRITE, &dwProt);
		vft[idx] = newFunc;
		DWORD dwTemp;
		VirtualProtect(&vft[idx], sizeof(void*), dwProt, &dwTemp);
	}

	static void Hook(uint64 Address, void* Detour, void** OG = nullptr)
	{
		MH_CreateHook(LPVOID(Address), Detour, OG);
		MH_EnableHook(LPVOID(Address));
	}
	
	static void Patch(uintptr_t ptr, uint8_t byte)
	{
		DWORD og;
		VirtualProtect(LPVOID(ptr), sizeof(byte), PAGE_EXECUTE_READWRITE, &og);
		*(uint8_t*)ptr = byte;
		VirtualProtect(LPVOID(ptr), sizeof(byte), og, &og);
	}

	static void PatchMulti(uintptr_t ptr, const uint8_t* bytes, size_t size) {
		DWORD oldProtect;
		VirtualProtect((LPVOID)ptr, size, PAGE_EXECUTE_READWRITE, &oldProtect);
		memcpy((void*)ptr, bytes, size);
		VirtualProtect((LPVOID)ptr, size, oldProtect, &oldProtect);
	}

	static bool PatchDword(void* address, uint32_t newValue) {
		DWORD oldProtect;
		if (!VirtualProtect(address, sizeof(uint32_t), PAGE_EXECUTE_READWRITE, &oldProtect))
			return false;

		*(uint32_t*)address = newValue;

		VirtualProtect(address, sizeof(uint32_t), oldProtect, &oldProtect);
		return true;
	}
	    
	template <typename T>
	T* StaticFindObject(std::string ObjectPath, UClass* Class = UObject::StaticClass()) {
		return (T*)Funcs::StaticFindObject(Class, nullptr, std::wstring(ObjectPath.begin(), ObjectPath.end()).c_str(), false);
	}
    
	template<typename T>
	T* StaticLoadObject(std::string name) {
		T* Object = StaticFindObject<T>(name);
		if (!Object) {
			auto Name = std::wstring(name.begin(), name.end()).c_str();
			UObject* BaseObject = Funcs::StaticLoadObject(T::StaticClass(), nullptr, Name, nullptr, 0, nullptr, false);
			Object = static_cast<T*>(BaseObject);
		}
		return Object;
	}

	template <typename T>
	inline T* Find(std::string ObjectPath, UClass* Class = T::StaticClass()) {
		T* Object = (T*)Funcs::StaticFindObject(Class, nullptr, std::wstring(ObjectPath.begin(), ObjectPath.end()).c_str(), false);
		if (!Object) {
			auto Name = std::wstring(ObjectPath.begin(), ObjectPath.end()).c_str();
			UObject* BaseObject = Funcs::StaticLoadObject(T::StaticClass(), nullptr, Name, nullptr, 0, nullptr, false);
			Object = static_cast<T*>(BaseObject);
		}
		return Object;
	}

	__forceinline static void HookVFT(void** _Vt, uint32_t _Ind, void* _Detour)
	{
		DWORD _Vo;
		VirtualProtect(_Vt + _Ind, 8, PAGE_EXECUTE_READWRITE, &_Vo);
		_Vt[_Ind] = _Detour;
		VirtualProtect(_Vt + _Ind, 8, _Vo, &_Vo);
	}
	static inline void* nullptrforhook = nullptr;
	
	template <typename _Ot = void*>
__forceinline static void Exec(const char* _Name, void* _Detour, _Ot& _Orig = nullptrforhook) {
		auto _Fn = StaticFindObject<UFunction>(_Name);
		if (!_Fn) return;
		if (!std::is_same_v<_Ot, void*>)
			_Orig = (_Ot)_Fn->ExecFunction;
		_Fn->ExecFunction = reinterpret_cast<UFunction::FNativeFuncPtr>(_Detour);
	}

	__forceinline static void ModifyInstruction(uintptr_t pinstrAddr, uintptr_t pDetourAddr)
	{
		uint8_t *DetourAddr = (uint8_t *)pDetourAddr;
		uint8_t *instrAddr = (uint8_t *)pinstrAddr;
		int64_t delta = (int64_t)(DetourAddr - (instrAddr + 5));
		auto addr = reinterpret_cast<int32_t *>(instrAddr + 1);
		DWORD dwProtection;
		VirtualProtect(addr, 4, PAGE_EXECUTE_READWRITE, &dwProtection);

		*addr = static_cast<int32_t>(delta);

		DWORD dwTemp;
		VirtualProtect(addr, 4, dwProtection, &dwTemp);
	}

	__forceinline static void ModifyInstructionLea(uintptr_t pinstrAddr, uintptr_t pDetourAddr)
	{
		uint8_t *DetourAddr = (uint8_t *)pDetourAddr;
		uint8_t *instrAddr = (uint8_t *)pinstrAddr;
		int64_t delta = (int64_t)(DetourAddr - (instrAddr + 5));
		auto addr = reinterpret_cast<int32_t *>(instrAddr + 1);
		DWORD dwProtection;
		VirtualProtect(addr, 4, PAGE_EXECUTE_READWRITE, &dwProtection);

		*addr = static_cast<int32_t>(delta);

		DWORD dwTemp;
		VirtualProtect(addr, 4, dwProtection, &dwTemp);
	}

	inline void* nullptrForHook = nullptr;
	
	template<typename Ct, typename Ot = void*>
	__forceinline static void ExecVFT(const char* Name, void* Detour, Ot& Orig = nullptrForHook) {
		auto Fn = StaticFindObject<UFunction>(Name);
		if (!Fn) return;

		uint32_t Ind = GetFunctionIdx(Fn);
		auto Vt = Ct::GetDefaultObj()->VTable;
    
		if (!std::is_same_v<Ot, void*>)
			Orig = (Ot)Vt[Ind];
    
		if (Vt && Detour && Ind >= 0) {
			DWORD Vo;
			if (VirtualProtect(Vt + Ind, sizeof(void*), PAGE_EXECUTE_READWRITE, &Vo)) {
				Vt[Ind] = Detour;
				VirtualProtect(Vt + Ind, sizeof(void*), Vo, &Vo);
			} else {
			}
		}
	}
	
	__forceinline UObject* InternalGet(FSoftObjectPtr* Ptr, UClass* Class)
	{
		if (!Ptr)
			return nullptr;

		auto Ret = Ptr->WeakPtr.ObjectIndex && Ptr->WeakPtr.ObjectSerialNumber ? Ptr->Get() : nullptr;
		if ((!Ret || !Ret->IsA(Class)) && Ptr->ObjectID.AssetPath.AssetName.ComparisonIndex > 0)
		{
			auto Path = Ptr->ObjectID.AssetPath.PackageName.GetRawString();
			if (Ptr->ObjectID.AssetPath.AssetName.ComparisonIndex > 0)
			{
				Path += "." + Ptr->ObjectID.AssetPath.AssetName.GetRawString();
			}
			std::cout << "Loading object from path: " << Path << std::endl;
			Ret = StaticLoadObject<UObject>(Path.c_str());
		}
		return Ret;
	}

	template <typename _Ct>
	__forceinline static void Every(uint32_t Ind, void* Detour) {
		for (int i = 0; i < UObject::GObjects->Num(); i++) {
			auto Obj = UObject::GObjects->GetByIndex(i);
			if (Obj && Obj->IsA(_Ct::StaticClass())) {
				HookVFT(Obj->VTable, Ind, Detour);
			}
		}
	}
	
	/*
	* Returns nullptr if Object is not the class your casting from
	*/
	template<typename T>
	__forceinline T* Cast(UObject* Object)
	{
		if (!Object) return nullptr;
		bool bIsA = Object->IsA(T::StaticClass());

		if (bIsA)
			return reinterpret_cast<T*>(Object);

		return nullptr;
	}

	template<typename T>
	__forceinline std::vector<T*> GetObjectsOfClass()
	{
		std::vector<T*> Objects;
		for (int i = 0; i < UObject::GObjects->Num(); i++)
		{
			T* Object = reinterpret_cast<T*>(UObject::GObjects->GetByIndex(i));
			if (!Object) continue;
			if (Object->IsA(T::StaticClass()))
			{
				Objects.push_back(Object);
			}
		}
		return Objects;
	}
}

template<typename UEType>
UEType* SDK::TSoftObjectPtr<UEType>::NewGet() const
{
	if (this->WeakPtr.ObjectIndex != -1)
		return Runtime::Cast<UEType>(UObject::GObjects->GetByIndex(this->WeakPtr.ObjectIndex));
    
	std::string AssetName = UKismetStringLibrary::Conv_NameToString(this->ObjectID.AssetPath.AssetName).ToString();
    
	for (int32 i = 0; i < UObject::GObjects->Num(); ++i)
	{
		UObject* Object = UObject::GObjects->GetByIndex(i);
		if (!Object)
			continue;
            
		if (Object->GetName().contains(AssetName))
		{
			UEType* CastedObject = Runtime::Cast<UEType>(Object);
			if (CastedObject)
				return CastedObject;
		}
	}
    
	std::string String = UKismetStringLibrary::Conv_NameToString(this->ObjectID.AssetPath.PackageName).ToString() + "." + UKismetStringLibrary::Conv_NameToString(this->ObjectID.AssetPath.AssetName).ToString();
	return Runtime::StaticLoadObject<UEType>(String);
}

template<typename T>
std::vector<T*> GetObjectsOfClass(UClass* Class = T::StaticClass())
{
	std::vector<T*> ArrayOfObjects;
	for (int i = 0; i < UObject::GObjects->Num(); i++)
	{
		UObject* Object = UObject::GObjects->GetByIndex(i);

		if (!Object)
			continue;

		if (Object->IsA(Class))
		{
			ArrayOfObjects.push_back(Runtime::Cast<T>(Object));
		}
	}

	return ArrayOfObjects;
}

template<typename T>
inline TArray<T*> GetAllObjectsOfClass(UClass* Class = T::StaticClass())
{
	TArray<T*> Objects{};

	for (int i = 0; i < UObject::GObjects->Num(); ++i)
	{
		UObject* Object = UObject::GObjects->GetByIndex(i);

		if (!Object)
			continue;

		if (Object->GetFullName().contains("Default"))
			continue;

		if (Object->GetFullName().contains("Test"))
			continue;
			
		if (Object->IsA(Class) && !Object->IsDefaultObject())
		{
			Objects.Add((T*)Object);
		}
	}

	return Objects;
}
