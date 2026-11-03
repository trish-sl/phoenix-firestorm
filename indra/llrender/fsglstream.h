    // Whether count textures of target can be made with glCreateTextures now without waiting
    // for the render thread. When not, more are requested without waiting, so they can be
    // shortly after. Always true when not recording. Main thread.
    bool reserveTextures(U32 target, U32 count);

    // While recording: the result of the query id's latest end or timestamp if the render thread has
    // collected it already. Never waits (a glGetQueryObject* read the cache can't answer does). False when
    // not recording, or when the result isn't known (yet, or since a DirectScope). Main thread.
