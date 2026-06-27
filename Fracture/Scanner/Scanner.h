#pragma once
#include <Windows.h>
#include <Psapi.h>
#include <vector>
#include <string>
#include <sstream>
using namespace std;

extern BYTE* Base;
extern DWORD Size;

namespace Memory
{

	enum ScanDirection
	{
		Forward,
		Backward
	};

	class Scanner
	{
	protected:
		uint64_t Address;
	public:
		Scanner(std::string pattern);
		Scanner(uint64_t Address) : Address(Address) {};
	public:
		void Relative(uint32_t Offset);
		void Absolute(uint32_t Offset);
		void ScanFor(std::vector<BYTE> BytesToFind, ScanDirection ScanDirection = ScanDirection::Forward);
		uint64_t Get() const;

		template<typename Type>
		Type GetAs()
		{
			return *reinterpret_cast<Type*>(Address);
		}
	};

	void InitalizeScanner(HMODULE hModule);

	void ParsePattern(string& pattern, vector<BYTE>& bytes, string& mask);

	bool DataCompare(const BYTE* data, const BYTE* pattern, const char* mask);;
}

