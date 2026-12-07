// Copyright (C) 2020-2021 Primate Labs Inc. All rights reserved.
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
//    * Neither the name of the copyright holder nor the names of its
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

#include <gtest/gtest.h>

#include "litehtml/document.h"
#include "litehtml/html.h"
#include "litehtml/string.h"
#include "test_container.h"

using namespace litehtml;

TEST(CSSStylesheetTest, Parse)
{
    std::string css =
        "/* A simple CSS stylesheet */\n"
        "body {\n"
        "  margin: 25px;\n"
        "  background-color: rgb(240,240,240);\n"
        "  font-family: roboto, arial, sans-serif;\n"
        "  font-size: 14px;\n"
        "}\n";

    test_container container;
    Document* document = new Document(&container, nullptr);
    CSSStylesheet s;
    MediaQueryList::ptr media;

    s.parse(css.c_str(), URL(), document, media);
}

TEST(CSSStylesheetTest, SelectCandidates)
{
    std::string css =
        "#main { color: red; }\n"
        "#MAIN { color: red; }\n"
        "#other { color: red; }\n"
        ".note { color: red; }\n"
        ".Note.extra { color: red; }\n"
        ".missing { color: red; }\n"
        "div { color: red; }\n"
        "p { color: red; }\n"
        "div.note { color: red; }\n"
        "* { color: red; }\n"
        "[title] { color: red; }\n"
        "a[href] { color: red; }\n";

    test_container container;
    Document* document = new Document(&container, nullptr);
    CSSStylesheet s;
    MediaQueryList::ptr media;

    s.parse(css.c_str(), URL(), document, media);
    s.sort_selectors();

    const CSSSelector::vector& selectors = s.selectors();
    ASSERT_FALSE(selectors.empty());

    std::vector<Element::ptr> elements;
    elements.push_back(document->create_element("div",
        string_map{{"id", "main"}, {"class", "note extra"}}));
    elements.push_back(
        document->create_element("p", string_map{{"class", "NOTE"}}));
    elements.push_back(
        document->create_element("p", string_map{{"id", "Other"}}));
    elements.push_back(
        document->create_element("span", string_map{{"title", "x"}}));
    elements.push_back(
        document->create_element("a", string_map{{"href", "y"}}));
    elements.push_back(document->create_element("div", string_map()));

    for (Element::ptr el : elements) {
        ASSERT_TRUE(el);

        std::vector<size_t> expected;
        for (size_t index = 0; index < selectors.size(); index++) {
            if (el->select(*selectors[index], false) != select_no_match) {
                expected.push_back(index);
            }
        }

        const char* id_value = el->get_attr("id");
        std::string id = id_value ? id_value : "";
        string_vector classes;
        const char* class_value = el->get_attr("class");
        if (class_value) {
            split_string(class_value, classes, " ");
        }

        std::vector<size_t> candidates;
        s.select_candidates(el->get_tagName(),
            classes,
            id_value ? &id : nullptr,
            candidates);

        std::vector<size_t> actual;
        for (size_t index : candidates) {
            if (el->select(*selectors[index], false) != select_no_match) {
                actual.push_back(index);
            }
        }

        EXPECT_FALSE(expected.empty());
        EXPECT_EQ(expected, actual);
    }
}
