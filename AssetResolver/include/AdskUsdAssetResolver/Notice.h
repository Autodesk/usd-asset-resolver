//
// Copyright 2025 Autodesk
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0
//
// Unless required by applicable law or agreed to in writing, software
// distributed under the License is distributed on an "AS IS" BASIS,
// WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
// See the License for the specific language governing permissions and
// limitations under the License.
//
#ifndef ADSK_USD_ASSET_RESOLVER_NOTICE_H
#define ADSK_USD_ASSET_RESOLVER_NOTICE_H

#include <AdskUsdAssetResolver/AdskUsdAssetResolver_export.h>
#include <AdskUsdAssetResolver/ContextData.h>

#include <pxr/base/tf/notice.h>
#include <pxr/pxr.h>

namespace Adsk {
namespace UsdAssetResolver {

// Notice class to signal that context data has changed.
// The type of context data that has changed is specified.
class ArContextDataChanged : public PXR_INTERNAL_NS::TfNotice
{
public:
    ArContextDataChanged(const ContextDataType& type);
    ADSKUSDASSETRESOLVER_EXPORT ~ArContextDataChanged() override;

    const ContextDataType& GetContextDataType() const { return m_type; }

private:
    ContextDataType m_type;
};

// Notice class to signal that context data changes are completed.
// This is useful to trigger actions that should only happen after all context data changes are done
// and stages have been reloaded.
class ArContextDataChangeCompleted : public PXR_INTERNAL_NS::TfNotice
{
public:
    ArContextDataChangeCompleted();
    ADSKUSDASSETRESOLVER_EXPORT ~ArContextDataChangeCompleted() override;
};

// Function to send context data changed notification.
// Looks up the prevent notification flag to avoid sending notifications
// when not desired.
// \param type The type of context data that has changed. Default is ALL.
// note: will reload all stages to ensure they are using the latest context data
ADSKUSDASSETRESOLVER_EXPORT
void SendContextDataChanged(const ContextDataType& type = ContextDataType::ALL);

// RAII class to prevent context data changed notification within its scope.
class ADSKUSDASSETRESOLVER_EXPORT PreventContextDataChangedNotification
{
public:
    PreventContextDataChangedNotification();
    ~PreventContextDataChangedNotification();
};
} // namespace UsdAssetResolver
} // namespace Adsk

#endif // ADSK_USD_ASSET_RESOLVER_NOTICE_H