#include <doctest/doctest.h>
#include "model/CursorIconDiagnostics.h"
using tacz::model::CursorIconDiagnostics;

TEST_CASE("Cursor diagnostic quotas remain independent from ordinary slot samples") {
    CursorIconDiagnostics samples;
    for (int n=0;n<1000;++n) samples.take(1,CursorIconDiagnostics::Ordinary,std::to_string(n));
    CHECK_FALSE(samples.take(1,CursorIconDiagnostics::Ordinary,"new"));
    CHECK(samples.take(1,CursorIconDiagnostics::Held,"same"));
    CHECK(samples.take(1,CursorIconDiagnostics::Cursor,"same"));
    CHECK(samples.take(1,CursorIconDiagnostics::Flying,"same"));
    CHECK(samples.take(1,CursorIconDiagnostics::RenderHeld,"same"));
    CHECK(samples.take(1,CursorIconDiagnostics::RenderCursor,"same"));
    CHECK_FALSE(samples.take(1,CursorIconDiagnostics::Cursor,"same"));
    int remaining=0;
    for (int n=0;n<1000;++n) remaining+=samples.take(1,CursorIconDiagnostics::Cursor,std::to_string(n));
    CHECK(remaining==95);
}
TEST_CASE("Cursor diagnostic values clear at world changes and explicit release") {
    CursorIconDiagnostics samples;
    CHECK_FALSE(samples.take(0,CursorIconDiagnostics::Cursor,"key"));
    CHECK(samples.take(1,CursorIconDiagnostics::Cursor,"key"));
    CHECK_FALSE(samples.take(1,CursorIconDiagnostics::Cursor,"key"));
    CHECK(samples.take(2,CursorIconDiagnostics::Cursor,"key"));
    CHECK_FALSE(samples.take(2,CursorIconDiagnostics::Cursor,"key"));
    samples.clear();
    CHECK(samples.take(2,CursorIconDiagnostics::Cursor,"key"));
}
