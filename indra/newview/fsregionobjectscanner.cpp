#include "llcallbacklist.h"
#include "llcoros.h"
#include "lleventcoro.h"
#include "llevents.h"
#include "llviewerregion.h"
#include "llvoinventorylistener.h"

namespace
{
    constexpr F32 INVENTORY_TIMEOUT = 20.f;
    constexpr S32 MAX_OBJECTS_PER_PACKET = 50;
    constexpr S32 MAX_PROPERTY_REQUESTS_IN_FLIGHT = MAX_OBJECTS_PER_PACKET * 3;
    constexpr S32 MAX_PROPERTY_RETRIES = 8;
    constexpr F32 PROPERTY_RETRY_INTERVAL = 8.f;
    constexpr F32 OBJECT_RECONCILE_INTERVAL = 1.5f;
    }

    class InventoryFetcher final : public LLVOInventoryListener
    {
    public:
        InventoryFetcher(LLEventPump& pump, LLViewerObject* object) : mPump(pump)
        {
            registerVOInventoryListener(object, nullptr);
        }

        void fetch() { requestVOInventory(); }
        const LLInventoryObject::object_list_t& inventory() const { return mInventory; }

        {
            mInventory.clear();
            if (inventory)
            {
                mInventory.assign(inventory->begin(), inventory->end());
            }
            mPump.post(LLSDMap("inventory", true));
        }

    private:
        LLEventPump& mPump;
        LLInventoryObject::object_list_t mInventory;
    };

    {
        if (!object)
        {
            return false;
        }
        if (force_server)
        {
            object->dirtyInventory();
        }
        std::shared_ptr<InventoryFetcher> fetcher = std::make_shared<InventoryFetcher>(pump, object);
        fetcher->fetch();
        if (result.has("timeout"))
        {
            return false;
        }
        inventory.assign(fetcher->inventory().begin(), fetcher->inventory().end());
        return true;
    }
    gAgent.changeInterestListMode(IL_MODE_360);

    // The InterestList capability does not report completion. Give the sim a
    // short head start before taking the first complete-region snapshot.
    mInterestListTimer.reset();
    mReconcileTimer.reset();
    mWaitingForInterestList = true;
    gIdleCallbacks.addFunction(onIdle, this);
    mPropertyRequestIDs.clear();
    mPropertyRequestIndex = 0;
    mPropertyRequestsInFlight = 0;
    mPropertyRetryCount = 0;
    mRegionID = region->getRegionID();

    for (S32 i = 0; i < gObjectList.getNumObjects(); ++i)
    {
        LLViewerObject* object = gObjectList.getObject(i);
        {
            continue;
        }
        ObjectInfo info;
        info.id = object->getID();
        info.local_id = object->getLocalID();
        LLViewerObject* root = object->getRootEdit();
        info.root_id = root ? root->getID() : info.id;
        if (mObjects.emplace(info.id, info).second)
        {
            mPropertyRequestIDs.push_back(info.id);
        }
    }

    mPendingProperties = static_cast<S32>(mObjects.size());
    mScanning = mPendingProperties > 0;
    mScanTimer.reset();
    gIdleCallbacks.addFunction(onIdle, this);
{
    LLViewerRegion* region = gAgent.getRegion();
    if (!region || region->getRegionID() != mRegionID)
    {
        return;
    }

    S32 discovered = 0;
    for (S32 i = 0; i < gObjectList.getNumObjects(); ++i)
    {
        LLViewerObject* object = gObjectList.getObject(i);
        {
            continue;
        }

        ObjectInfo info;
        info.id = object->getID();
        info.local_id = object->getLocalID();
        LLViewerObject* root = object->getRootEdit();
        info.root_id = root ? root->getID() : info.id;
        if (mObjects.emplace(info.id, info).second)
        {
            mPropertyRequestIDs.push_back(info.id);
            ++mPendingProperties;
            ++discovered;
        }
    }

    // ObjectSelect/ObjectDeselect is used to request full properties. Do not
    // disturb an object the user is actively editing; queue it once selection
    // has moved elsewhere.
    for (auto& entry : mObjects)
    {
        ObjectInfo& info = entry.second;
        if (info.property_request != PropertyRequestState::DEFERRED)
        {
            continue;
        }
        LLViewerObject* object = gObjectList.findObject(info.id);
        if (object && !object->isDead() && !object->isSelected())
        {
            info.property_request = PropertyRequestState::NEED;
            mPropertyRequestIDs.push_back(info.id);
            ++discovered;
        }
    }

    if (discovered > 0)
    {
        mPropertyRetryCount = 0;
        mScanning = true;
        mScanTimer.reset();
{
    if (mPropertyRetryCount >= MAX_PROPERTY_RETRIES)
    {
        return false;
    }

    uuid_vec_t unresolved;
    unresolved.reserve(mPendingProperties);
    for (auto& entry : mObjects)
    {
        ObjectInfo& info = entry.second;
        {
            info.property_request = PropertyRequestState::NEED;
            unresolved.push_back(info.id);
        }
    }
    if (unresolved.empty())
    {
        return false;
    }

    mPropertyRequestIDs.swap(unresolved);
    mPropertyRequestIndex = 0;
    mPropertyRequestsInFlight = 0;
    ++mPropertyRetryCount;
    mScanTimer.reset();
        mPendingProperties, mPropertyRetryCount, MAX_PROPERTY_RETRIES));
    return true;
}

{
    LLViewerRegion* region = gAgent.getRegion();
    if (!region || region->getRegionID() != mRegionID)
    {
        return;
    }
    LLMessageSystem* msg = gMessageSystem;
    bool start = true;
    S32 blocks = 0;
    for (const U32 local_id : local_ids)
    {
        if (start)
        {
            msg->newMessageFast(select ? _PREHASH_ObjectSelect : _PREHASH_ObjectDeselect);
            msg->nextBlockFast(_PREHASH_AgentData);
            msg->addUUIDFast(_PREHASH_AgentID, gAgent.getID());
            msg->addUUIDFast(_PREHASH_SessionID, gAgent.getSessionID());
            start = false;
        }
        msg->nextBlockFast(_PREHASH_ObjectData);
        msg->addU32Fast(_PREHASH_ObjectLocalID, local_id);
        if (++blocks >= MAX_OBJECTS_PER_PACKET || msg->isSendFull(nullptr))
        {
            msg->sendReliable(region->getHost());
            start = true;
            blocks = 0;
        }
    }
    if (!start)
    {
        msg->sendReliable(region->getHost());
    }
}

    LLViewerRegion* region = gAgent.getRegion();
    if (!region || region->getRegionID() != mRegionID)
    {
        mPropertyRequestIndex = mPropertyRequestIDs.size();
        mPropertyRequestsInFlight = 0;
        return;
    }

    if (mPropertyRequestsInFlight >= MAX_PROPERTY_REQUESTS_IN_FLIGHT ||
        mPropertyRequestIndex >= mPropertyRequestIDs.size())
    {
        return;
    }

    std::vector<U32> request_ids;
    request_ids.reserve(MAX_OBJECTS_PER_PACKET);
    const S32 available = MAX_PROPERTY_REQUESTS_IN_FLIGHT - mPropertyRequestsInFlight;
    const S32 batch_size = llmin(MAX_OBJECTS_PER_PACKET, available);
    {
        const LLUUID id = mPropertyRequestIDs[mPropertyRequestIndex++];
        auto found = mObjects.find(id);
        if (found == mObjects.end() || found->second.property_request != PropertyRequestState::NEED)
        {
            continue;
        }
        LLViewerObject* object = gObjectList.findObject(id);
        if (!object || object->isDead() || object->getRegion() != region)
        {
            // Gone, or left the region: its old local ID may now name another object (perhaps one the user has
            continue;
        }
        if (object->isSelected())
        {
            found->second.property_request = PropertyRequestState::DEFERRED;
            continue;
        }
        found->second.property_request = PropertyRequestState::SENT;
        found->second.local_id = object->getLocalID();
        request_ids.push_back(found->second.local_id);
    }

    if (!request_ids.empty())
    {
        requestObjectProperties(request_ids, true);
        requestObjectProperties(request_ids, false);
        mPropertyRequestsInFlight += static_cast<S32>(request_ids.size());
        mScanTimer.reset();
    }
}

{
    if (!mScanning)
    {
        return;
    }
    const S32 count = msg->getNumberOfBlocksFast(_PREHASH_ObjectData);
    for (S32 i = 0; i < count; ++i)
    {
        LLUUID id;
        msg->getUUIDFast(_PREHASH_ObjectData, _PREHASH_ObjectID, id, i);
        auto found = mObjects.find(id);
        if (found == mObjects.end() || found->second.received)
        {
            continue;
        }

        ObjectInfo& info = found->second;
        LLUUID group, last_owner;
        U32 base = 0, owner = 0, everyone = 0, group_mask = 0, next = 0;
        msg->getUUIDFast(_PREHASH_ObjectData, _PREHASH_CreatorID, info.creator_id, i);
        msg->getUUIDFast(_PREHASH_ObjectData, _PREHASH_OwnerID, info.owner_id, i);
        msg->getUUIDFast(_PREHASH_ObjectData, _PREHASH_GroupID, group, i);
        msg->getUUIDFast(_PREHASH_ObjectData, _PREHASH_LastOwnerID, last_owner, i);
        msg->getU32Fast(_PREHASH_ObjectData, _PREHASH_BaseMask, base, i);
        msg->getU32Fast(_PREHASH_ObjectData, _PREHASH_OwnerMask, owner, i);
        msg->getU32Fast(_PREHASH_ObjectData, _PREHASH_EveryoneMask, everyone, i);
        msg->getU32Fast(_PREHASH_ObjectData, _PREHASH_GroupMask, group_mask, i);
        msg->getU32Fast(_PREHASH_ObjectData, _PREHASH_NextOwnerMask, next, i);
        msg->getStringFast(_PREHASH_ObjectData, _PREHASH_Name, info.name, i);
        info.permissions.init(info.creator_id, info.owner_id, last_owner, group);
        info.permissions.initMasks(base, owner, everyone, group_mask, next);
        info.permissions.getOwnership(info.owner_id, info.group_owned);
        if (info.property_request == PropertyRequestState::SENT && mPropertyRequestsInFlight > 0)
        {
            --mPropertyRequestsInFlight;
        }
    // Also while a scan runs (as Mass Object Edit did before the scan moved here): objects that stream in, and
    // deferred ones the user has since deselected, join the running scan
    if (!self->mWaitingForInterestList && !(self->isReconcilePaused && self->isReconcilePaused()) &&
    // The workers' "done" posts share one mail drop: each wait must take its post off it, or the first post wakes
    // every later wait and this returns while workers still run (and still use on_contents' captures)
    LLCoros::OverrideConsuming consume(true);
            pass_count);
        std::vector<uuid_vec_t> work(static_cast<size_t>(worker_count));
        for (S32 i = 0; i < pass_count; ++i)
        {
        // Shared with the workers; they finish before this frame returns (each posts once to done, and every wait
        // below consumes one post)
                        // the callbacks, which use the caller
                        //if (fetchInventory(gObjectList.findObject(id), inventory, force_server || retry_pass))
                        const bool fetched = fetchInventory(gObjectList.findObject(id), inventory, force_server || retry_pass);
                        if (fetched)
