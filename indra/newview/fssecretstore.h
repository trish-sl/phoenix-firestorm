/**
 * @file fssecretstore.h
 * @brief Encrypted storage for access tokens and API keys
 *
 * $LicenseInfo:firstyear=2026&license=fsviewerlgpl$
 * Phoenix Firestorm Viewer Source Code
 * Copyright (C) 2026, The Phoenix Firestorm Project, Inc.
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation;
 * version 2.1 of the License only.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Lesser General Public License for more details.
 *
 * You should have received a copy of the GNU Lesser General Public
 * License along with this library; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA  02110-1301  USA
 *
 * The Phoenix Firestorm Project, Inc., 1831 Oakwood Drive, Fairmont, Minnesota 56031-3225 USA
 * http://www.firestormviewer.org
 * $/LicenseInfo$
 */

#ifndef FS_SECRETSTORE_H
#define FS_SECRETSTORE_H

#include "llpointer.h"
#include "llsd.h"

#include <string>
#include <vector>

class LLControlGroup;
class LLSecAPIBasicHandler;

// Keeps access tokens and API keys out of the plain text settings files.
//
// Uses the same encryption as the saved logins, but in files of its own.
//
// Main thread only.
class FSSecretStore
{
public:
    // Shared by all accounts: the translation service keys
    static FSSecretStore& global();
    // The account that is logging in or logged in, for account-specific tokens (like primfeed, flickr, etc.)
    static FSSecretStore& account();

    LLSD get(const std::string& name);
    std::string getString(const std::string& name) { return get(name).asString(); }

    // Saves right away. An empty value removes the stored value.
    void set(const std::string& name, const LLSD& value);

    // Moves secrets that an older viewer version left in this settings file into the store.
    void migrate(const std::string& settings_file);

    static const std::string FILENAME;

private:
    FSSecretStore(LLControlGroup& settings, bool per_account, const std::vector<std::string>& names);
    ~FSSecretStore();

    bool open();
    bool save();
    LLSD getOldSetting(const std::string& name) const;
    void clearOldSetting(const std::string& name);

    LLControlGroup&                 mSettings; // where older versions kept these secrets
    const bool                      mPerAccount;
    const std::vector<std::string>  mNames;
    std::string                     mPath;
    LLPointer<LLSecAPIBasicHandler> mHandler;
};

#endif // FS_SECRETSTORE_H
