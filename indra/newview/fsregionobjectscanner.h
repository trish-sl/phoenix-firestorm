
    struct ObjectInfo
    {
        LLUUID id;
        LLUUID root_id;
        LLUUID creator_id;
        LLUUID owner_id;
        U32 local_id{ 0 };
        std::string name;
        LLPermissions permissions;
        PropertyRequestState property_request{ PropertyRequestState::NEED };
        bool received{ false };
        bool group_owned{ false };
        std::string creator_name;
        std::string creator_search_name;
        std::string owner_name;
        std::string owner_search_name;
    void reconcileObjects();
    bool retryUnresolvedProperties();
    void requestObjectProperties(const std::vector<U32>& local_ids, bool select);
    void processObjectProperties(LLMessageSystem* msg);
    LLFrameTimer mInterestListTimer;
    LLFrameTimer mReconcileTimer;
    S32 mPendingProperties{ 0 };
    S32 mPropertyRequestsInFlight{ 0 };
    S32 mPropertyRetryCount{ 0 };
