# Original Blacklist biographies and challenge inbox

The new `career_rivals_source.py` exports private NCB1 data from pinned USA
GAMEPLAY, English text and Speed.dol inputs. Its source format strings come from
`uiRepSheetRivalBio::RefreshHeader` at80127ADC: the five formats at803E0984,
803E0798,803E09A0,803E09BC and803E09D8 resolve original NAME, AKA, BIO, CAR and
STRENGTH text for all15 rivals. `uiSMSMessage::Setup`8012E7AC and
`RefreshHeader`8012E8C0 supply SMS_MESSAGE_%d, SMS_MESSAGE_%d_FROM and
SMS_MESSAGE_%d_SUBJECT at803DF93C/803DF94C/803DF978. Original language bytes
remain unchanged in the packet.

The original generic `stategraph_race_bin_rival_unlocked_handler_stateenter`
queues `EAddSMS(SMSRivalChallenge)` when its numeric ID is positive, then unlocks
each source BossRaces entry. The exporter decodes and verifies the original Lua
payload/prototype and executes60 observed cases for the15 source definitions,
including zero and multiple boss entries, checking the exact notification order.
Sonny's challenge ID is20; Taz's is29. Negative source IDs remain absent, not
invented messages. Final bin1 has custom story behavior outside this generic
native ledger.

Source `GManager::AddSMS`801B2D38 suppresses duplicates already present in the
inbox or pending list. `CareerSettings::GetSMSMessage`8015FD7C bounds150 records,
4 bytes each. `DispatchSMSMessage`801B2E5C places an actual message in state2 and
assigns its source sort order. Native NPS owns a bounded persistent subset for
rival challenge messages: actual challenge delivery and source boss unlock are
one transaction; the message is later marked read only after its real content
has been presented and explicitly closed. It does not model the complete pending
voice scheduler, unrelated messages or original process pointers.

`mw_career_rivals` validates packet bounds/CRC, all15 records, numeric IDs,
string boundaries and termination. Its page renderer preserves every source
nonspace glyph while wrapping at38 columns and converting source quote glyphs
for the native ASCII font. Native presentation uses the existing two-screen
frontend and is an adaptation of the original content, not a claim of identical
GameCube layout/artwork.

Private result: `/workspace/port-research/career-rivals/native-v1/career-rivals.ncb`,
8152 bytes, SHA256
`20677e4f441bfb8a8ae4521906917ffc4a5dddda215b65c25cd458ff3581c696`.
Original text is not checked into Git. Host tests check all source text pagination,
packet truncation and forged offset/size/ID rejection. The full profile fixture
covers genuine challenge delivery/deduplication/read status and Alias-bound
save/load together with race prizes, full pink-slip ownership and cash markers.
