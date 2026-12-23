/**
 * @file fssecretstore.cpp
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

#include "llviewerprecompiledheaders.h"

#include "fssecretstore.h"

#include "lldir.h"
#include "llfile.h"
#include "llsdserialize.h"
#include "llsdutil.h"
#include "llsecapi.h"
#include "llsechandler_basic.h"
#include "llviewercontrol.h"

const std::string FSSecretStore::FILENAME = "fs_secrets.dat";

namespace
{
    const std::string DATA_TYPE = "secrets";

    bool isEmptySecret(const LLSD& value)
    {
        return value.isUndefined() || (value.isString() && value.asString().empty()) || (value.isMap() && value.size() == 0);
    }
}

// static
FSSecretStore& FSSecretStore::global()
{
    static FSSecretStore store(gSavedSettings, false, { "GoogleTranslateAPIKey", "AzureTranslateAPIKey", "DeepLTranslateAPIKey" });
    return store;
}

// static
FSSecretStore& FSSecretStore::account()
{
    static FSSecretStore store(gSavedPerAccountSettings, true, { "ExodusFlickrToken", "ExodusFlickrTokenSecret", "FSPrimfeedOAuthToken" });
    return store;
}

FSSecretStore::FSSecretStore(LLControlGroup& settings, bool per_account, const std::vector<std::string>& names)
    : mSettings(settings), mPerAccount(per_account), mNames(names)
{
}

FSSecretStore::~FSSecretStore() = default;

bool FSSecretStore::open()
{
    const std::string path = gDirUtilp->getExpandedFilename(mPerAccount ? LL_PATH_PER_SL_ACCOUNT : LL_PATH_USER_SETTINGS, FILENAME);
    if (path.empty())
    {
        // No account yet. The handler would open the saved logins if it was given an empty path.
        return false;
    }

    // The path changes when a failed login is followed by one with another account
    if (mHandler.isNull() || path != mPath)
    {
        mPath = path;
        mHandler = new LLSecAPIBasicHandler(path, LLStringUtil::null);
        try
        {
            mHandler->init();
        }
        catch (const LLProtectedDataException& ex)
        {
            // Happens when the file comes from another computer. The user has to connect or enter the keys again.
            LL_WARNS("SecretStore") << "Cannot read " << path << ": " << ex.what() << LL_ENDL;
        }
    }
    return true;
}

// Writes the file and reads it back, because the handler does not report write errors
bool FSSecretStore::save()
{
    mHandler->syncProtectedMap();

    LLPointer<LLSecAPIBasicHandler> written = new LLSecAPIBasicHandler(mPath, LLStringUtil::null);
    try
    {
        written->init();
    }
    catch (const LLProtectedDataException& ex)
    {
        LL_WARNS("SecretStore") << "Cannot read back " << mPath << ": " << ex.what() << LL_ENDL;
        return false;
    }

    for (const std::string& name : mNames)
    {
        if (!llsd_equals(written->getProtectedData(DATA_TYPE, name), mHandler->getProtectedData(DATA_TYPE, name)))
        {
            LL_WARNS("SecretStore") << "Could not save " << name << " to " << mPath << LL_ENDL;
            return false;
        }
    }
    return true;
}

LLSD FSSecretStore::getOldSetting(const std::string& name) const
{
    LLControlVariablePtr control = mSettings.getControl(name);
    return control ? control->getValue() : LLSD();
}

void FSSecretStore::clearOldSetting(const std::string& name)
{
    if (LLControlVariablePtr control = mSettings.getControl(name))
    {
        control->resetToDefault(true);
    }
}

LLSD FSSecretStore::get(const std::string& name)
{
    if (open())
    {
        LLSD value = mHandler->getProtectedData(DATA_TYPE, name);
        if (!isEmptySecret(value))
        {
            return value;
        }
    }
    // Only has a value when it could not be moved to the store
    return getOldSetting(name);
}

void FSSecretStore::set(const std::string& name, const LLSD& value)
{
    if (!open())
    {
        LL_WARNS("SecretStore") << "No account, not saving " << name << LL_ENDL;
        return;
    }

    clearOldSetting(name);

    const LLSD old_value = mHandler->getProtectedData(DATA_TYPE, name);
    if (isEmptySecret(value))
    {
        if (old_value.isUndefined())
        {
            return;
        }
        mHandler->deleteProtectedData(DATA_TYPE, name);
    }
    else
    {
        if (llsd_equals(old_value, value))
        {
            return;
        }
        mHandler->setProtectedData(DATA_TYPE, name, value);
    }
    save();
}

void FSSecretStore::migrate(const std::string& settings_file)
{
    bool has_old_secrets = false;
    for (const std::string& name : mNames)
    {
        has_old_secrets |= !isEmptySecret(getOldSetting(name));
    }
    if (!has_old_secrets || !open())
    {
        return;
    }

    // Take the values from the file and not from the loaded settings: after a failed login those
    // can still hold values of the previous account.
    LLSD settings;
    {
        llifstream file(settings_file.c_str());
        if (!file.is_open() || LLSDSerialize::fromXML(settings, file) == LLSDParser::PARSE_FAILURE || !settings.isMap())
        {
            return;
        }
    }

    std::vector<std::string> moved;
    for (const std::string& name : mNames)
    {
        if (settings.has(name))
        {
            const LLSD value = settings[name]["Value"];
            if (!isEmptySecret(value))
            {
                // Replaces a stored value: this one was put there later, by an older version or a restored backup
                mHandler->setProtectedData(DATA_TYPE, name, value);
            }
            settings.erase(name);
            moved.push_back(name);
        }
    }
    if (moved.empty())
    {
        return;
    }
    if (!save())
    {
        LL_WARNS("SecretStore") << "Leaving the secrets in " << settings_file << LL_ENDL;
        return;
    }

    // The next save of the settings leaves them out as well
    for (const std::string& name : moved)
    {
        clearOldSetting(name);
    }

    // Do not wait for that save: it does not happen after a crash or a failed login
    const std::string temp_file = settings_file + ".tmp";
    bool written = false;
    llofstream file(temp_file.c_str());
    if (file.is_open())
    {
        LLSDSerialize::toPrettyXML(settings, file);
        file.close();
        written = !file.fail() && LLFile::rename(temp_file, settings_file) == 0;
        if (!written)
        {
            LLFile::remove(temp_file);
        }
    }
    if (written)
    {
        LL_INFOS("SecretStore") << "Moved " << moved.size() << " secrets from " << settings_file << " to " << mPath << LL_ENDL;
    }
    else
    {
        LL_WARNS("SecretStore") << "Could not remove the secrets from " << settings_file << " yet" << LL_ENDL;
    }
}
