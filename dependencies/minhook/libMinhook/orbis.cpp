#include <scebase_common.h>

#include "windows_wrapper.h"
#include "orbis.h"

static bool IsHeadSlot(thread** candidate)
{
	constexpr size_t prevOffset = offsetof(thread, next) + sizeof(void*);

	auto currentThread = reinterpret_cast<thread*>(scePthreadSelf());
	for (int i = 0; i < 0x10000; i++)
	{
		auto prevSlot = *reinterpret_cast<thread***>(reinterpret_cast<uintptr_t>(currentThread) + prevOffset);
		if (prevSlot == candidate)
			return true;

		if (prevSlot == nullptr)
			return false;

		currentThread = reinterpret_cast<thread*>(reinterpret_cast<uintptr_t>(prevSlot) - offsetof(thread, next));
	}
	return false;
}

static thread** FindHeadSlot(void* tailNext)
{
	int library = sceKernelLoadStartModule("libkernel.sprx", 0, nullptr, 0, nullptr, nullptr);
	if (library <= 0)
		return nullptr;

	SceKernelModuleInfo moduleInfo;
	moduleInfo.size = sizeof(SceKernelModuleInfo);
	if (sceKernelGetModuleInfo(library, &moduleInfo) != 0)
		return nullptr;

	for (uint32_t i = 0; i < moduleInfo.segmentCount && i < 4; i++)
	{
		const auto& segment = moduleInfo.segmentInfo[i];
		if (!(segment.prot & SCE_KERNEL_PROT_CPU_RW))
			continue;

		auto slots = reinterpret_cast<void**>(segment.address);
		for (size_t j = 1; j < segment.size / sizeof(void*); j++)
		{
			if (slots[j] == tailNext && IsHeadSlot(reinterpret_cast<thread**>(&slots[j - 1])))
				return reinterpret_cast<thread**>(&slots[j - 1]);
		}
	}
	return nullptr;
}

thread* GetThreadListHead()
{
	static thread** headSlot = nullptr;

	auto tail = reinterpret_cast<thread*>(scePthreadSelf());
	while (tail->next != nullptr)
		tail = tail->next;

	void* tailNext = &tail->next;
	if (headSlot == nullptr || reinterpret_cast<void**>(headSlot)[1] != tailNext)
		headSlot = FindHeadSlot(tailNext);

	return headSlot ? *headSlot : nullptr;
}

thread* GetByName(const char* name)
{
	for (auto currentThread = GetThreadListHead(); currentThread != nullptr; currentThread = currentThread->next)
	{
		char threadName[32];
		if (sceKernelGetThreadName(currentThread->tid, threadName) < 0)
			return nullptr;

		if (strcmp(threadName, name) == 0)
			return currentThread;
	}
	return nullptr;
}

thread* GetById(uint32_t id)
{
	for (auto currentThread = GetThreadListHead(); currentThread != nullptr; currentThread = currentThread->next)
	{
		if (currentThread->tid == id)
			return currentThread;
	}
	return nullptr;
}
