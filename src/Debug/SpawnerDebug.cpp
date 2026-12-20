#include "SpawnerDebug.h"

#include <windows.h>
#include <cstdint>
#include <cstdio>
#include <cstring>

#include <SDK/Core/Logger.h>
#include <SDK/Dumper/MemoryDumper.h>

namespace
{
    using GetSpawnerInstanceFn = void *(__fastcall *)(int);

    constexpr uintptr_t SPAWNER_SLOT_ROLE1 = 0x87D060;
    constexpr uintptr_t SPAWNER_SLOT_ROLE23 = 0x87D068;

    constexpr size_t SPAWNER_OBJECT_SIZE = 0x50;

    constexpr char GET_INSTANCE_SYMBOL[] =
        "?getInstance@DynamicEntitySpawner@coregame@@SAPEAV12@W4NetworkRole@net@@@Z";

    constexpr char SPAWN_AT_SYMBOL[] =
        "?spawnAt@DynamicEntitySpawner@coregame@@QEAAPEAVEntityState@2@V?$GlobalIDPointer@VEntityArchetype@content@@@r@@VSIMDTransform@m@@V?$function@$$A6AXV?$GlobalIDPointer@VEntityArchetype@content@@@r@@PEAVEntityState@coregame@@@Z@std@@@Z";

    Logger logger("SpawnerDebug");

    static bool IsReadableAddress(const void *address)
    {
        if (!address)
            return false;

        MEMORY_BASIC_INFORMATION mbi{};

        if (!VirtualQuery(address, &mbi, sizeof(mbi)))
            return false;

        if (mbi.State != MEM_COMMIT)
            return false;

        if (mbi.Protect & (PAGE_NOACCESS | PAGE_GUARD))
            return false;

        return true;
    }

    static bool IsExecutableAddress(const void *address)
    {
        if (!IsReadableAddress(address))
            return false;

        MEMORY_BASIC_INFORMATION mbi{};

        if (!VirtualQuery(address, &mbi, sizeof(mbi)))
            return false;

        const DWORD protection = mbi.Protect & 0xFF;

        return protection == PAGE_EXECUTE ||
               protection == PAGE_EXECUTE_READ ||
               protection == PAGE_EXECUTE_READWRITE ||
               protection == PAGE_EXECUTE_WRITECOPY;
    }

    static bool SafeRead(const void *address, void *output, SIZE_T size)
    {
        SIZE_T bytesRead = 0;

        return ReadProcessMemory(
                   GetCurrentProcess(),
                   address,
                   output,
                   size,
                   &bytesRead) &&
               bytesRead == size;
    }

    static void InspectObjectHeader(void *object)
    {
        static Logger logger("Object Inspector");

        logger.Log("========== OBJECT INSPECTOR ==========");
        logger.Log("Object: %p", object);

        if (!IsReadableAddress(object))
        {
            logger.Log("Object address is not readable!");
            return;
        }

        MEMORY_BASIC_INFORMATION mbi{};
        VirtualQuery(object, &mbi, sizeof(mbi));

        logger.Log(
            "Region: %p | Size: %llu | State: 0x%lX | Protect: 0x%lX",
            mbi.BaseAddress,
            static_cast<unsigned long long>(mbi.RegionSize),
            mbi.State,
            mbi.Protect);

        uintptr_t vtable = 0;

        if (!SafeRead(object, &vtable, sizeof(vtable)))
        {
            logger.Log("Could not read object vtable pointer.");
            return;
        }

        logger.Log("VTable: 0x%llX",
                   static_cast<unsigned long long>(vtable));

        if (!IsReadableAddress(reinterpret_cast<void *>(vtable)))
        {
            logger.Log("VTable address is not readable!");
            return;
        }

        logger.Log("VTable entries:");

        for (int i = 0; i < 16; ++i)
        {
            uintptr_t function = 0;

            if (!SafeRead(
                    reinterpret_cast<void *>(vtable + i * sizeof(uintptr_t)),
                    &function,
                    sizeof(function)))
            {
                logger.Log("[%02d] <unreadable>", i);
                break;
            }

            const bool executable =
                IsExecutableAddress(reinterpret_cast<void *>(function));

            logger.Log(
                "[%02d] 0x%llX %s",
                i,
                static_cast<unsigned long long>(function),
                executable ? "[EXECUTABLE]" : "[NOT EXECUTABLE]");
        }

        logger.Log("========== END INSPECTOR ==========");
    }

    HMODULE GetCoregame()
    {
        return GetModuleHandleA("coregame_rmdwin10_f.dll");
    }

    void *ReadPointer(const void *address)
    {
        void *value = nullptr;
        SIZE_T bytesRead = 0;

        if (!ReadProcessMemory(
                GetCurrentProcess(),
                address,
                &value,
                sizeof(value),
                &bytesRead) ||
            bytesRead != sizeof(value))
        {
            return nullptr;
        }

        return value;
    }

    void InspectExports(HMODULE module)
    {
        logger.Log("========== DynamicEntitySpawner exports ==========");

        const char *symbols[] = {
            GET_INSTANCE_SYMBOL,
            SPAWN_AT_SYMBOL,
            "?update@DynamicEntitySpawner@coregame@@QEAAXXZ",
            "?spawnInternal@DynamicEntitySpawner@coregame@@AEAAPEAVEntityState@2@V?$GlobalIDPointer@VEntityArchetype@content@@@r@@AEBVGlobalID@5@V?$function@$$A6AXV?$GlobalIDPointer@VEntityArchetype@content@@@r@@PEAVEntityState@coregame@@@Z@std@@@Z"};

        const uintptr_t base = reinterpret_cast<uintptr_t>(module);

        for (const char *symbol : symbols)
        {
            FARPROC address = GetProcAddress(module, symbol);

            if (!address)
            {
                logger.Log("NOT FOUND: %s", symbol);
                continue;
            }

            const uintptr_t function =
                reinterpret_cast<uintptr_t>(address);

            logger.Log(
                "%s | Address: %p | RVA: 0x%llX",
                symbol,
                address,
                static_cast<unsigned long long>(function - base));
        }
    }

    void DumpSpawnerObject(const char *name, void *object)
    {
        logger.Log("========== %s ==========", name);

        if (!object)
        {
            logger.Log("Instance is null.");
            return;
        }

        MemoryDumper::Dump(
            name,
            object,
            SPAWNER_OBJECT_SIZE);

        MemoryDumper::DumpVTable(
            name,
            object,
            16);

        void *internal = ReadPointer(
            static_cast<const uint8_t *>(object) + 0x10);

        logger.Log("Internal pointer: %p", internal);

        if (internal)
        {
            //InspectObjectHeader(internal);
            MemoryDumper::Dump(
                "Spawner Internal Object",
                internal,
                0x60);
        }
    }

    static void InspectRTTI(void* object)
{
    static Logger logger("SpawnerDebug");

    uintptr_t vtable = 0;

    if (!SafeRead(object, &vtable, sizeof(vtable)))
    {
        logger.Log("RTTI: failed to read vtable");
        return;
    }

    uintptr_t locatorAddress = 0;

    if (!SafeRead(
        reinterpret_cast<void*>(vtable - sizeof(uintptr_t)),
        &locatorAddress,
        sizeof(locatorAddress)))
    {
        logger.Log("RTTI: failed to read CompleteObjectLocator");
        return;
    }

    struct CompleteObjectLocator
    {
        uint32_t signature;
        uint32_t offset;
        uint32_t cdOffset;
        uint32_t typeDescriptor;
        uint32_t classDescriptor;
        uint32_t self;
    };

    CompleteObjectLocator locator{};

    if (!SafeRead(
        reinterpret_cast<void*>(locatorAddress),
        &locator,
        sizeof(locator)))
    {
        logger.Log("RTTI: failed to read locator");
        return;
    }

    if (locator.signature != 1)
    {
        logger.Log("RTTI: unexpected signature: %u", locator.signature);
        return;
    }

    uintptr_t imageBase = reinterpret_cast<uintptr_t>(
        GetModuleHandleA(nullptr)
    );

    uintptr_t typeDescriptor =
        imageBase + locator.typeDescriptor;

    char className[256]{};

    if (!SafeRead(
        reinterpret_cast<void*>(typeDescriptor + 16),
        className,
        sizeof(className) - 1))
    {
        logger.Log("RTTI: failed to read type descriptor");
        return;
    }

    className[sizeof(className) - 1] = '\0';

    logger.Log("========== RTTI ==========");
    logger.Log("VTable: %p", reinterpret_cast<void*>(vtable));
    logger.Log("CompleteObjectLocator: %p",
        reinterpret_cast<void*>(locatorAddress));
    logger.Log("TypeDescriptor: %p",
        reinterpret_cast<void*>(typeDescriptor));
    logger.Log("Class: %s", className);
}

    void InspectInstances(HMODULE module)
    {
        FARPROC raw = GetProcAddress(module, GET_INSTANCE_SYMBOL);

        if (!raw)
        {
            logger.Log("getInstance export not found.");
            return;
        }

        GetSpawnerInstanceFn getInstance = nullptr;
        static_assert(sizeof(getInstance) == sizeof(raw));

        std::memcpy(&getInstance, &raw, sizeof(getInstance));

        logger.Log("========== getInstance ==========");

        for (int role = 1; role <= 3; ++role)
        {
            void *instance = getInstance(role);

            logger.Log("NetworkRole %d -> %p", role, instance);
        }

        void *role1 = getInstance(1);
        void *role2 = getInstance(2);
        void *role3 = getInstance(3);

        logger.Log("========== Singleton slots ==========");

        const uintptr_t base = reinterpret_cast<uintptr_t>(module);

        void *slot1 = ReadPointer(
            reinterpret_cast<const void *>(base + SPAWNER_SLOT_ROLE1));

        void *slot23 = ReadPointer(
            reinterpret_cast<const void *>(base + SPAWNER_SLOT_ROLE23));

        logger.Log("Slot Role 1: %p | getInstance: %p", slot1, role1);
        logger.Log("Slot Role 2/3: %p | getInstance(2): %p", slot23, role2);
        logger.Log("getInstance(3): %p", role3);

        logger.Log("========== Spawner objects ==========");

        InspectRTTI(role1);
        DumpSpawnerObject("Role 1", role1);
        InspectRTTI(role2);
        DumpSpawnerObject("Role 2", role2);

        if (role3 && role3 != role2)
            DumpSpawnerObject("Role 3", role3);

        logger.Log("========== Slot comparison ==========");

        logger.Log("Role 1 slot matches: %s",
                   slot1 == role1 ? "YES" : "NO");

        logger.Log("Role 2 slot matches: %s",
                   slot23 == role2 ? "YES" : "NO");

        logger.Log("Role 3 slot matches: %s",
                   slot23 == role3 ? "YES" : "NO");
    }
}

void SpawnerDebug::Dump()
{
    HMODULE module = GetCoregame();

    if (!module)
    {
        logger.Log("coregame_rmdwin10_f.dll not found.");
        return;
    }

    logger.Log("coregame base: %p", module);

    InspectExports(module);
    InspectInstances(module);

    Logger::Flush();
}