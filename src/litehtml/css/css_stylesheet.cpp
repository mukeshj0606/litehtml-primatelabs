// Copyright (c) 2013, Yuri Kobets (tordex)
// Copyright (C) 2020-2021 Primate Labs Inc.
// All rights reserved.
//
// Redistribution and use in source and binary forms, with or without
// modification, are permitted provided that the following conditions are
// met:
//
//    * Redistributions of source code must retain the above copyright
// notice, this list of conditions and the following disclaimer.
//    * Redistributions in binary form must reproduce the above
// copyright notice, this list of conditions and the following disclaimer
// in the documentation and/or other materials provided with the
// distribution.
//    * Neither the name of the copyright holders nor the names of their
// contributors may be used to endorse or promote products derived from
// this software without specific prior written permission.
//
// THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS
// "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT
// LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR
// A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT
// OWNER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL,
// SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT
// LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE,
// DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY
// THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
// (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
// OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.

#include "litehtml/css/css_stylesheet.h"

#include <algorithm>
#include <cctype>
#include <iostream>

#include "litehtml/css/css_parser.h"
#include "litehtml/document.h"
#include "litehtml/document_container.h"
#include "litehtml/html.h"

namespace litehtml {

size_t CSSStylesheet::selector_index_hash::operator()(
    const std::string& value) const
{
    size_t hash = 0;
    for (char c : value) {
        hash = hash * 31 + (unsigned char)tolower(c);
    }
    return hash;
}

bool CSSStylesheet::selector_index_equal::operator()(const std::string& lhs,
    const std::string& rhs) const
{
    if (lhs.size() != rhs.size()) {
        return false;
    }
    for (size_t i = 0; i < lhs.size(); i++) {
        if (tolower(lhs[i]) != tolower(rhs[i])) {
            return false;
        }
    }
    return true;
}

void CSSStylesheet::parse(const std::string& str,
    const URL&,
    const Document*,
    const MediaQueryList::ptr&)
{
    CSSParser parser(str);
    parser.parse_stylesheet(this);
}

void CSSStylesheet::parse_css_url(const std::string& str, std::string& url)
{
    url = "";
    size_t pos1 = str.find('(');
    size_t pos2 = str.find(')');
    if (pos1 != std::string::npos && pos2 != std::string::npos) {
        url = str.substr(pos1 + 1, pos2 - pos1 - 1);
        if (url.length()) {
            if (url[0] == '\'' || url[0] == '"') {
                url.erase(0, 1);
            }
        }
        if (url.length()) {
            if (url[url.length() - 1] == '\'' ||
                url[url.length() - 1] == '"') {
                url.erase(url.length() - 1, 1);
            }
        }
    }
}

void CSSStylesheet::sort_selectors()
{
    std::sort(selectors_.begin(),
        selectors_.end(),
        [](const CSSSelector::ptr& v1, const CSSSelector::ptr& v2) {
            return (*v1) < (*v2);
        });
    build_selector_index();
}

void CSSStylesheet::build_selector_index()
{
    unkeyed_selector_indices_.clear();
    tag_selector_indices_.clear();
    class_selector_indices_.clear();
    id_selector_indices_.clear();

    for (size_t index = 0; index < selectors_.size(); index++) {
        const CSSElementSelector& right = selectors_[index]->m_right;
        const CSSAttributeSelector* id = nullptr;
        const CSSAttributeSelector* css_class = nullptr;

        for (const auto& attr : right.m_attrs) {
            if (attr.condition != kSelectEqual) {
                continue;
            }
            if (!id && attr.attribute == "id" && !attr.val.empty()) {
                id = &attr;
            } else if (!css_class && attr.attribute == "class" &&
                !attr.class_val.empty()) {
                css_class = &attr;
            }
        }

        if (id) {
            id_selector_indices_[id->val].push_back(index);
        } else if (css_class) {
            class_selector_indices_[css_class->class_val.front()].push_back(index);
        } else if (!right.m_tag.empty() && right.m_tag != "*") {
            tag_selector_indices_[right.m_tag].push_back(index);
        } else {
            unkeyed_selector_indices_.push_back(index);
        }
    }

    selector_index_valid_ = true;
}

void CSSStylesheet::select_candidates(const String& tag,
    const string_vector& classes,
    const std::string* id,
    std::vector<size_t>& candidates) const
{
    candidates.clear();
    if (!selector_index_valid_) {
        candidates.reserve(selectors_.size());
        for (size_t index = 0; index < selectors_.size(); index++) {
            candidates.push_back(index);
        }
        return;
    }

    std::vector<const std::vector<size_t>*> buckets;
    buckets.reserve(classes.size() + 3);

    auto add_bucket = [&buckets](const selector_index& index,
                          const std::string& key) {
        auto match = index.find(key);
        if (match != index.end() &&
            std::find(buckets.begin(), buckets.end(), &match->second) ==
                buckets.end()) {
            buckets.push_back(&match->second);
        }
    };

    if (!unkeyed_selector_indices_.empty()) {
        buckets.push_back(&unkeyed_selector_indices_);
    }
    add_bucket(tag_selector_indices_, tag);
    if (id && !id->empty()) {
        add_bucket(id_selector_indices_, *id);
    }
    for (const auto& css_class : classes) {
        add_bucket(class_selector_indices_, css_class);
    }

    size_t candidate_count = 0;
    for (const auto* bucket : buckets) {
        candidate_count += bucket->size();
    }
    candidates.reserve(candidate_count);

    std::vector<size_t> positions(buckets.size(), 0);
    while (true) {
        size_t next_bucket = buckets.size();
        size_t next_index = selectors_.size();
        for (size_t bucket = 0; bucket < buckets.size(); bucket++) {
            if (positions[bucket] < buckets[bucket]->size()) {
                size_t index = (*buckets[bucket])[positions[bucket]];
                if (index < next_index) {
                    next_index = index;
                    next_bucket = bucket;
                }
            }
        }
        if (next_bucket == buckets.size()) {
            break;
        }
        candidates.push_back(next_index);
        positions[next_bucket]++;
    }
}

#if defined(ENABLE_JSON)

nlohmann::json CSSStylesheet::json() const
{
    nlohmann::json result;

    result["selectors"] = nlohmann::json::array();

    for (auto selector: selectors_) {
        result["selectors"].push_back(selector->json());
    }

    return result;
}

#endif // ENABLE_JSON

} // namespace litehtml
