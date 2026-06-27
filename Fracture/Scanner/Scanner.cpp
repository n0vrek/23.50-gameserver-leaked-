#include "pch.h"
#include "Scanner.h"

BYTE* Base = 0;
DWORD Size = 0;

void Memory::InitalizeScanner(HMODULE hModule)
{
	Base = reinterpret_cast<BYTE*>(GetModuleHandle(0));

	MODULEINFO modInfo{ };
	if (GetModuleInformation(GetCurrentProcess(), hModule, &modInfo, sizeof(modInfo)))
		Size = modInfo.SizeOfImage;
}

void Memory::ParsePattern(string& pattern, vector<BYTE>& bytes, string& mask)
{
	istringstream iss(pattern);
	string byteStr;
	while (iss >> byteStr) {
		if (byteStr == "??" || byteStr == "?") {
			bytes.push_back(0x00);
			mask += '?';
		}
		else {
			bytes.push_back(static_cast<BYTE>(strtoul(byteStr.c_str(), nullptr, 16)));
			mask += 'x';
		}
	}
}

bool Memory::DataCompare(const BYTE* data, const BYTE* pattern, const char* mask)
{
	for (; *mask; ++mask, ++data, ++pattern) {
		if (*mask == 'x' && *data != *pattern)
			return false;
	}
	return true;
}

Memory::Scanner::Scanner(std::string pattern)
{
	std::vector<BYTE> patternBytes;
	string mask;
	ParsePattern(pattern, patternBytes, mask);

	bool found = false;
	BYTE* end = Base + Size - patternBytes.size();
	for (BYTE* addr = Base; addr < end; ++addr) {
		if (DataCompare(addr, patternBytes.data(), mask.c_str())) {
			Address = reinterpret_cast<uint64_t>(addr);
			found = true;
			break;
		}
	}

	if (!found)
	{
		Address = 0;
		printf("Failed to find pattern: %s", pattern.c_str());
	}
}

void Memory::Scanner::Relative(uint32_t Offset)
{
	int32_t RelativeOffset = *reinterpret_cast<int32_t*>(Address + Offset);
	Address = ((Address + Offset + 4) + RelativeOffset);
}

void Memory::Scanner::Absolute(uint32_t Offset)
{
	Address = Address + Offset;
}

void Memory::Scanner::ScanFor(std::vector<BYTE> BytesToFind, Memory::ScanDirection direction)
{
	if (!Address || BytesToFind.empty()) return;

	const size_t patternSize = BytesToFind.size();
	const SIZE_T scanLength = 0x800;

	for (size_t i = 0; i < scanLength; ++i)
	{
		uint8_t* ptr = reinterpret_cast<uint8_t*>(
			direction == ScanDirection::Forward ? Address + i : Address - i
			);

		if (memcmp(ptr, BytesToFind.data(), patternSize) == 0)
		{
			Address = reinterpret_cast<uint64_t>(ptr);
			return;
		}
	}

	Address = 0;
}

uint64_t Memory::Scanner::Get() const
{
	return Address;
}

