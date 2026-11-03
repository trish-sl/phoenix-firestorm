// Main thread
void FSDecodedTextureCache::setAvatarOnly(const LLUUID& id, bool avatar_only)
{
    if (avatar_only)
    {
        mAvatarOnly.insert(id);
    }
    else
    {
        mAvatarOnly.erase(id);
    }
}

// Any thread
bool FSDecodedTextureCache::isAvatarOnly(const LLUUID& id) const
{
    return mAvatarOnly.count(id) != 0;
}

    if (isAvatarOnly(id))
    {
        return;
    }
