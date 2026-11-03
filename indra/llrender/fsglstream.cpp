
        // Main thread while recording: whether n objects of target can be made now without
        // waiting. When not, a refill (growing as call's) is queued so they can be shortly after.
        static bool reserve(GLenum target, GLsizei n)
        {
            takeIncoming();
            std::vector<GLuint>& pool = sPools[target];
            if (pool.size() >= (size_t)n)
            {
                return true;
            }
            bool& queued = sRefillQueued[target];
            if (!queued)
            {
                GLsizei& next_batch = sBatches.emplace(target, 64).first->second;
                const GLsizei batch = std::max<GLsizei>(n, next_batch);
                next_batch = std::min<GLsizei>(next_batch * 2, OBJECT_BATCH_MAX);
                queued = true;
                FSGLStream::recordCall(&refill, ((U64)target << 32) | (U64)(U32)batch);
            }
            return false;
        }
    }

    bool reserveTextures(U32 target, U32 count)
    {
        {
            return true;
        }
        return Custom<FSGL_ID_glCreateTextures>::reserve((GLenum)target, (GLsizei)count);
    }

    bool reserveTextures(U32, U32) { return true; }
    bool peekQueryResult(U32, U64&) { return false; }
