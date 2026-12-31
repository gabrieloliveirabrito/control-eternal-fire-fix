#include "SpawnerDebug.h"

#include <windows.h>
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include <SDK/Core/Logger.h>
#include <SDK/Dumper/MemoryDumper.h>
#include <SDK/Game/Entity/GlobalIDMap.h>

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

        logger.Debug("========== OBJECT INSPECTOR ==========");
        logger.Debug("Object: %p", object);

        if (!IsReadableAddress(object))
        {
            logger.Debug("Object address is not readable!");
            return;
        }

        MEMORY_BASIC_INFORMATION mbi{};
        VirtualQuery(object, &mbi, sizeof(mbi));

        logger.Debug(
            "Region: %p | Size: %llu | State: 0x%lX | Protect: 0x%lX",
            mbi.BaseAddress,
            static_cast<unsigned long long>(mbi.RegionSize),
            mbi.State,
            mbi.Protect);

        uintptr_t vtable = 0;

        if (!SafeRead(object, &vtable, sizeof(vtable)))
        {
            logger.Debug("Could not read object vtable pointer.");
            return;
        }

        logger.Debug("VTable: 0x%llX",
                   static_cast<unsigned long long>(vtable));

        if (!IsReadableAddress(reinterpret_cast<void *>(vtable)))
        {
            logger.Debug("VTable address is not readable!");
            return;
        }

        logger.Debug("VTable entries:");

        for (int i = 0; i < 16; ++i)
        {
            uintptr_t function = 0;

            if (!SafeRead(
                    reinterpret_cast<void *>(vtable + i * sizeof(uintptr_t)),
                    &function,
                    sizeof(function)))
            {
                logger.Debug("[%02d] <unreadable>", i);
                break;
            }

            const bool executable =
                IsExecutableAddress(reinterpret_cast<void *>(function));

            logger.Debug(
                "[%02d] 0x%llX %s",
                i,
                static_cast<unsigned long long>(function),
                executable ? "[EXECUTABLE]" : "[NOT EXECUTABLE]");
        }

        logger.Debug("========== END INSPECTOR ==========");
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
        logger.Debug("========== DynamicEntitySpawner exports ==========");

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
                logger.Debug("NOT FOUND: %s", symbol);
                continue;
            }

            const uintptr_t function =
                reinterpret_cast<uintptr_t>(address);

            logger.Debug(
                "%s | Address: %p | RVA: 0x%llX",
                symbol,
                address,
                static_cast<unsigned long long>(function - base));
        }
    }

    void DumpSpawnerObject(const char *name, void *object)
    {
        logger.Debug("========== %s ==========", name);

        if (!object)
        {
            logger.Debug("Instance is null.");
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

        logger.Debug("Internal pointer: %p", internal);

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
        logger.Debug("RTTI: failed to read vtable");
        return;
    }

    uintptr_t locatorAddress = 0;

    if (!SafeRead(
        reinterpret_cast<void*>(vtable - sizeof(uintptr_t)),
        &locatorAddress,
        sizeof(locatorAddress)))
    {
        logger.Debug("RTTI: failed to read CompleteObjectLocator");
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
        logger.Debug("RTTI: failed to read locator");
        return;
    }

    if (locator.signature != 1)
    {
        logger.Debug("RTTI: unexpected signature: %u", locator.signature);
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
        logger.Debug("RTTI: failed to read type descriptor");
        return;
    }

    className[sizeof(className) - 1] = '\0';

    logger.Debug("========== RTTI ==========");
    logger.Debug("VTable: %p", reinterpret_cast<void*>(vtable));
    logger.Debug("CompleteObjectLocator: %p",
        reinterpret_cast<void*>(locatorAddress));
    logger.Debug("TypeDescriptor: %p",
        reinterpret_cast<void*>(typeDescriptor));
    logger.Debug("Class: %s", className);
}

    static bool GetRttClassName(const void *object, char *out, size_t outSize)
    {
        if (object == nullptr || out == nullptr || outSize == 0)
            return false;

        out[0] = '\0';

        uintptr_t vtable = 0;
        if (!SafeRead(object, &vtable, sizeof(vtable)) || vtable == 0)
            return false;

        uintptr_t locatorValue = 0;
        if (!SafeRead(
                reinterpret_cast<const void *>(vtable - sizeof(uintptr_t)),
                &locatorValue,
                sizeof(locatorValue)))
        {
            return false;
        }

        HMODULE module = nullptr;
        if (!GetModuleHandleExA(
                GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
                    GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                reinterpret_cast<LPCSTR>(vtable),
                &module) ||
            module == nullptr)
        {
            return false;
        }

        const uintptr_t imageBase = reinterpret_cast<uintptr_t>(module);
        const uintptr_t locatorAddress =
            locatorValue < 0x100000000ULL ? imageBase + locatorValue : locatorValue;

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
                reinterpret_cast<const void *>(locatorAddress),
                &locator,
                sizeof(locator)) ||
            locator.signature != 1)
        {
            return false;
        }

        // MSVC x64 RTTI stores image-relative 32-bit RVAs.
        const uintptr_t typeDescriptor =
            imageBase + static_cast<uintptr_t>(locator.typeDescriptor);

        char mangled[256]{};
        if (!SafeRead(
                reinterpret_cast<const void *>(typeDescriptor + 16),
                mangled,
                sizeof(mangled) - 1))
        {
            return false;
        }

        const char *name = mangled;
        if (mangled[0] == '.' && mangled[1] == '?' && mangled[2] == 'A' &&
            (mangled[3] == 'V' || mangled[3] == 'U'))
        {
            name = mangled + 4;
        }

        const char *at = std::strchr(name, '@');
        const size_t length = at != nullptr
                                  ? static_cast<size_t>(at - name)
                                  : std::strlen(name);

        if (length == 0)
            return false;

        const size_t copyLength =
            length < outSize - 1 ? length : outSize - 1;
        std::memcpy(out, name, copyLength);
        out[copyLength] = '\0';
        return true;
    }

    static void DumpGlobalIDMap()
    {
        logger.Debug("========== GlobalIDMap ==========");

        if (!GlobalIDMap::IsAvailable())
        {
            logger.Debug("GlobalIDMap exports are unavailable.");
            return;
        }

        void *instance = GlobalIDMap::GetInstance();
        logger.Debug(
            "Instance: %p | active: %d | capacity: %d | validity: %u",
            instance,
            GlobalIDMap::GetNumEntries(),
            GlobalIDMap::GetMaxEntries(),
            GlobalIDMap::GetValidityNumber());

        if (instance == nullptr)
            return;

        std::vector<GlobalIDMap::Entry> entries;
        if (!GlobalIDMap::Snapshot(entries))
        {
            logger.Debug("Failed to snapshot GlobalIDMap.");
            return;
        }

        logger.Debug("Snapshot entries: %zu", entries.size());

        std::vector<std::uint16_t> classIds;
        classIds.reserve(entries.size());

        for (const GlobalIDMap::Entry &entry : entries)
            classIds.push_back(entry.classId);

        std::sort(classIds.begin(), classIds.end());
        classIds.erase(
            std::unique(classIds.begin(), classIds.end()),
            classIds.end());

        logger.Debug("========== GlobalIDMap classes ==========");

        for (std::uint16_t classId : classIds)
        {
            size_t count = 0;
            const char *sampleName = "<unknown>";

            char className[256]{};

            for (const GlobalIDMap::Entry &entry : entries)
            {
                if (entry.classId != classId)
                    continue;

                ++count;

                if (count == 1 &&
                    entry.pointer != nullptr &&
                    GetRttClassName(entry.pointer, className, sizeof(className)))
                {
                    sampleName = className;
                }
            }

            logger.Debug(
                "class=0x%04X count=%zu sample=%s",
                static_cast<unsigned int>(classId),
                count,
                sampleName);
        }

        std::sort(
            entries.begin(),
            entries.end(),
            [](const GlobalIDMap::Entry &left, const GlobalIDMap::Entry &right)
            {
                if (left.classId != right.classId)
                    return left.classId < right.classId;
                return left.globalId < right.globalId;
            });

        logger.Debug("========== GlobalIDMap entities ==========");

        constexpr size_t kMaxLoggedEntityEntries = 1024;
        size_t logged = 0;
        size_t matched = 0;

        for (const GlobalIDMap::Entry &entry : entries)
        {
            char className[256]{};
            const bool hasName =
                entry.pointer != nullptr &&
                GetRttClassName(entry.pointer, className, sizeof(className));
            const char *name = hasName ? className : "<unknown>";

            if (hasName &&
                std::strstr(className, "Entity") == nullptr &&
                std::strstr(className, "Archetype") == nullptr &&
                std::strstr(className, "GameObject") == nullptr)
            {
                continue;
            }

            ++matched;

            if (logged < kMaxLoggedEntityEntries)
            {
                logger.Debug(
                    "GID=0x%016llX class=0x%04X id=0x%012llX ptr=%p rtti=%s",
                    static_cast<unsigned long long>(entry.globalId),
                    static_cast<unsigned int>(entry.classId),
                    static_cast<unsigned long long>(entry.id),
                    entry.pointer,
                    name);
                ++logged;
            }
        }

        if (matched > logged)
        {
            logger.Debug(
                "Logged %zu of %zu entity-like GlobalIDMap entries.",
                logged,
                matched);
        }
    }

    void InspectInstances(HMODULE module)
    {
        FARPROC raw = GetProcAddress(module, GET_INSTANCE_SYMBOL);

        if (!raw)
        {
            logger.Debug("getInstance export not found.");
            return;
        }

        GetSpawnerInstanceFn getInstance = nullptr;
        static_assert(sizeof(getInstance) == sizeof(raw));

        std::memcpy(&getInstance, &raw, sizeof(getInstance));

        logger.Debug("========== getInstance ==========");

        for (int role = 1; role <= 3; ++role)
        {
            void *instance = getInstance(role);

            logger.Debug("NetworkRole %d -> %p", role, instance);
        }

        void *role1 = getInstance(1);
        void *role2 = getInstance(2);
        void *role3 = getInstance(3);

        logger.Debug("========== Singleton slots ==========");

        const uintptr_t base = reinterpret_cast<uintptr_t>(module);

        void *slot1 = ReadPointer(
            reinterpret_cast<const void *>(base + SPAWNER_SLOT_ROLE1));

        void *slot23 = ReadPointer(
            reinterpret_cast<const void *>(base + SPAWNER_SLOT_ROLE23));

        logger.Debug("Slot Role 1: %p | getInstance: %p", slot1, role1);
        logger.Debug("Slot Role 2/3: %p | getInstance(2): %p", slot23, role2);
        logger.Debug("getInstance(3): %p", role3);

        logger.Debug("========== Spawner objects ==========");

        InspectRTTI(role1);
        DumpSpawnerObject("Role 1", role1);
        InspectRTTI(role2);
        DumpSpawnerObject("Role 2", role2);

        if (role3 && role3 != role2)
            DumpSpawnerObject("Role 3", role3);

        logger.Debug("========== Slot comparison ==========");

        logger.Debug("Role 1 slot matches: %s",
                   slot1 == role1 ? "YES" : "NO");

        logger.Debug("Role 2 slot matches: %s",
                   slot23 == role2 ? "YES" : "NO");

        logger.Debug("Role 3 slot matches: %s",
                   slot23 == role3 ? "YES" : "NO");
    }
}

void SpawnerDebug::Dump()
{
    HMODULE module = GetCoregame();

    if (!module)
    {
        logger.Debug("coregame_rmdwin10_f.dll not found.");
        return;
    }

    logger.Debug("coregame base: %p", module);

    InspectExports(module);
    InspectInstances(module);
    DumpGlobalIDMap();

    Logger::Flush();
}