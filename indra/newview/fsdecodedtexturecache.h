    // Main thread, when a fetch is requested: textures seen only on avatars (their bakes, what they
    // wear and their attachments) are neither stored nor loaded. Each avatar brings hundreds of
    // textures seldom seen again, and writing or reading their raw pixels when someone arrives
    // added hundreds of MB of disk traffic and page faults at once.
    void setAvatarOnly(const LLUUID& id, bool avatar_only);
    bool isAvatarOnly(const LLUUID& id) const; // any thread


