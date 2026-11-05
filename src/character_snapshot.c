#include "character_snapshot.h"

#include "database.h"
#include <limits.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

int cg_character_snapshot_replace(cg_database *database, const cg_character_snapshot *snapshot)
{
    static const char prefix[] = "REPLACE INTO tbl_character ( WhichType, BaseImageNumber, BaseBaseImageNumber, MapId, Floor, X, Y, Dir, Lv, Hp, ForcePoint, Vital, Str, Tough, Quick, Magic, Luck, Tribe, Attrib_Earth, Attrib_Water, Attrib_Fire, Attrib_Wind, Poison, Sleep, Stone, Drunk, Confusion, Amnesia, Critical, Counter, HitRate, Avoid, ItemLimit, HaveSkillLimit, DeadCount, DamageCount, KillPetCount, LastTimeSetLuck, Injury, WalkInterval, LoopInterval, Exp, LevelUpPoint, ImageType, NameColor, AllocPoint, EatTime, ThankFlower, DataPlaceNumber, RegistNumber, MainJob, JobRank, JobAncestry, FaceImageNumber, Gold, Crystal, PoolGold, Power, Dex, Intelligence, Charm, Fame, IndexOfEqTitle, `SavePoint`, DefaultPet, ChatVolume, HelpPoint, LoginCount, TalkCount, GetPetCount, SendMailCount, MergeItemCount, WalkCount, DeadPetCount, ResurrectPetCount, HealPetCount, CaptureCount, OtherFlg, FameGetValue, FameGetTime, FameAutoDownTime, SickLevel, RenewalFlg, EndEvent1, EndEvent2, EndEvent3, EndEvent4, EndEvent5, EndEvent6, EndEvent7, EndEvent8, EndEvent9, EndEvent10, EndEvent11, EndEvent12, EndEvent13, EndEvent14, EndEvent15, EndEvent16, EndEvent17, EndEvent18, EndEvent19, EndEvent20, EndEvent21, EndEvent22, EndEvent23, EndEvent24, EndEvent25, EndEvent26, EndEvent27, EndEvent28, EndEvent29, EndEvent30, EndEvent31, EndEvent32, NowEvent1, NowEvent2, NowEvent3, NowEvent4, NowEvent5, NowEvent6, NowEvent7, NowEvent8, NowEvent9, NowEvent10, NowEvent11, NowEvent12, NowEvent13, NowEvent14, NowEvent15, NowEvent16, NowEvent17, NowEvent18, NowEvent19, NowEvent20, NowEvent21, NowEvent22, NowEvent23, NowEvent24, NowEvent25, NowEvent26, NowEvent27, NowEvent28, NowEvent29, NowEvent30, NowEvent31, NowEvent32, Recipe1, Recipe2, Recipe3, Recipe4, Recipe5, Recipe6, Recipe7, Recipe8, Recipe9, Recipe10, Recipe11, Recipe12, Recipe13, Recipe14, Recipe15, Recipe16, Recipe17, Recipe18, Recipe19, Recipe20, Recipe21, Recipe22, Recipe23, Recipe24, Recipe25, Recipe26, Recipe27, Recipe28, Recipe29, Recipe30, Recipe31, Recipe32, Recipe33, Recipe34, Recipe35, Recipe36, Recipe37, Recipe38, Recipe39, Recipe40, Recipe41, Recipe42, Recipe43, Recipe44, Recipe45, Recipe46, Recipe47, Recipe48, Recipe49, Recipe50, Recipe51, Recipe52, Recipe53, Recipe54, Recipe55, Recipe56, Recipe57, Recipe58, Recipe59, Recipe60, Recipe61, Recipe62, Recipe63, Recipe64, Album1, Album2, Album3, Album4, Album5, Album6, Album7, Album8, Album9, Album10, Album11, Album12, Album13, Album14, Album15, Album16, Album17, Album18, Album19, Album20, Album21, Album22, Album23, Album24, Album25, Album26, Album27, Album28, Album29, Album30, Album31, Album32, MaxPoolPetHaveLimit, MaxPoolItemHaveLimit, DuelPoint, PopupNameColor, Position, Debugger, DungeonClr_1, DungeonClr_2, DungeonClr_3, LastSaveTime, RankDownFlg, Penalty, LoginPoint, FeverResetTime, FeverHaveTime, HouseId, HouseLimit, TimeOutDungeonId, TimeOutServerNumber, OriginalImageNumber, Name, OwnTitle, CdKey, DataFlg1, PetSeqNo1, PetSeqNo2, PetSeqNo3, PetSeqNo4, PetSeqNo5, Title1, TitleMakeId1, Title2, TitleMakeId2, Title3, TitleMakeId3, Title4, TitleMakeId4, Title5, TitleMakeId5, Title6, TitleMakeId6, Title7, TitleMakeId7, Title8, TitleMakeId8, Title9, TitleMakeId9, Title10, TitleMakeId10, Title11, TitleMakeId11, Title12, TitleMakeId12, Title13, TitleMakeId13, Title14, TitleMakeId14, Title15, TitleMakeId15, Title16, TitleMakeId16, Title17, TitleMakeId17, Title18, TitleMakeId18, Title19, TitleMakeId19, Title20, TitleMakeId20, Title21, TitleMakeId21, Title22, TitleMakeId22, Title23, TitleMakeId23, Title24, TitleMakeId24, guildID, titleID, sequence, closenessMonster0, closenessMonster1, closenessMonster2, sortType, globalFlag1, globalFlag2, globalFlag3, globalFlag4, globalFlag5, globalFlag6, globalFlag7, globalFlag8, globalFlag9, globalFlag10, globalFlag11, globalFlag12, globalFlag13, globalFlag14, globalFlag15, globalFlag16, Title25, TitleMakeId25, Title26, TitleMakeId26, Title27, TitleMakeId27, Title28, TitleMakeId28, Title29, TitleMakeId29, Title30, TitleMakeId30, Title31, TitleMakeId31, Title32, TitleMakeId32, Title33, TitleMakeId33, Title34, TitleMakeId34, Title35, TitleMakeId35, Title36, TitleMakeId36, Title37, TitleMakeId37, Title38, TitleMakeId38, Title39, TitleMakeId39, Title40, TitleMakeId40, Title41, TitleMakeId41, Title42, TitleMakeId42, Title43, TitleMakeId43, Title44, TitleMakeId44, Title45, TitleMakeId45, Title46, TitleMakeId46, Title47, TitleMakeId47, Title48, TitleMakeId48, Title49, TitleMakeId49, Title50, TitleMakeId50, Title51, TitleMakeId51, Title52, TitleMakeId52, Title53, TitleMakeId53, Title54, TitleMakeId54, Title55, TitleMakeId55, Title56, TitleMakeId56, Title57, TitleMakeId57, Title58, TitleMakeId58, Title59, TitleMakeId59, Title60, TitleMakeId60, Title61, TitleMakeId61, Title62, TitleMakeId62, Title63, TitleMakeId63, Title64, TitleMakeId64, globalFlagT1, globalFlagT2, globalFlagT3, globalFlagT4, globalFlagT5, globalFlagT6, globalFlagT7, globalFlagT8 ) VALUES(";
    cg_database_statement *query = NULL;
    size_t prefix_length = sizeof(prefix) - 1;
    char *sql;
    size_t i;
    int result;

    if (database == NULL || snapshot == NULL || snapshot->count != 431 ||
        snapshot->values == NULL || snapshot->lengths == NULL) return 0;
    sql = malloc(prefix_length + 863);
    if (sql == NULL) return 0;
    memcpy(sql, prefix, prefix_length);
    for (i = 0; i < 431; ++i) {
        sql[prefix_length + i * 2] = '?';
        sql[prefix_length + i * 2 + 1] = i == 430 ? ')' : ',';
    }
    sql[prefix_length + 862] = '\0';
    result = cg_database_prepare(database, sql, &query);
    free(sql);
    if (result != CG_DATABASE_OK || cg_database_bind_parameter_count(query) != 431) goto failed;
    for (i = 0; i < 431; ++i) {
        if (snapshot->values[i] == NULL) result = cg_database_bind_null(query, (int)i + 1);
        else {
            if (snapshot->lengths[i] > INT_MAX) goto failed;
            result = cg_database_bind_text(query, (int)i + 1, (const char *)snapshot->values[i],
                                        (int)snapshot->lengths[i]);
        }
        if (result != CG_DATABASE_OK) goto failed;
    }
    if (cg_database_step(query) != CG_DATABASE_DONE) goto failed;
    return cg_database_finalize(query) == CG_DATABASE_OK;

failed:
    cg_database_finalize(query);
    return 0;
}

int cg_character_snapshot_clone(const cg_character_snapshot *source, cg_character_snapshot **out)
{
    cg_character_snapshot *pending;
    size_t i;

    if (source == NULL || out == NULL ||
        (source->count != 0 && (source->values == NULL || source->lengths == NULL)) ||
        source->count > SIZE_MAX / sizeof(*pending->values) ||
        source->count > SIZE_MAX / sizeof(*pending->lengths)) return 0;
    pending = calloc(1, sizeof(*pending));
    if (pending == NULL) return 0;
    if (source->count != 0) {
        pending->values = calloc(source->count, sizeof(*pending->values));
        pending->lengths = calloc(source->count, sizeof(*pending->lengths));
        if (pending->values == NULL || pending->lengths == NULL) goto failed;
    }
    pending->count = source->count;
    for (i = 0; i < source->count; ++i) {
        size_t length = source->lengths[i];

        if (source->values[i] == NULL) continue;
        if (length == SIZE_MAX) goto failed;
        pending->values[i] = malloc(length + 1);
        if (pending->values[i] == NULL) goto failed;
        memcpy(pending->values[i], source->values[i], length);
        pending->values[i][length] = '\0';
        pending->lengths[i] = length;
    }
    *out = pending;
    return 1;

failed:
    cg_character_snapshot_free(pending);
    return 0;
}

void cg_character_snapshot_free(cg_character_snapshot *snapshot)
{
    size_t i;

    if (snapshot == NULL) return;
    for (i = 0; i < snapshot->count; ++i) free(snapshot->values[i]);
    free(snapshot->values);
    free(snapshot->lengths);
    free(snapshot);
}

int cg_character_snapshot_load(cg_database *database, const char *cdkey, int registration,
                                cg_character_snapshot **out)
{
    static const char sql[] = "SELECT  WhichType, BaseImageNumber, BaseBaseImageNumber, MapId, Floor, X, Y, Dir, Lv, Hp, ForcePoint, Vital, Str, Tough, Quick, Magic, Luck, Tribe, Attrib_Earth, Attrib_Water, Attrib_Fire, Attrib_Wind, Poison, Sleep, Stone, Drunk, Confusion, Amnesia, Critical, Counter, HitRate, Avoid, ItemLimit, HaveSkillLimit, DeadCount, DamageCount, KillPetCount, LastTimeSetLuck, Injury, WalkInterval, LoopInterval, Exp, LevelUpPoint, ImageType, NameColor, AllocPoint, EatTime, ThankFlower, DataPlaceNumber, RegistNumber, MainJob, JobRank, JobAncestry, FaceImageNumber, Gold, Crystal, PoolGold, Power, Dex, Intelligence, Charm, Fame, IndexOfEqTitle, `SavePoint`, DefaultPet, ChatVolume, HelpPoint, LoginCount, TalkCount, GetPetCount, SendMailCount, MergeItemCount, WalkCount, DeadPetCount, ResurrectPetCount, HealPetCount, CaptureCount, OtherFlg, FameGetValue, FameGetTime, FameAutoDownTime, SickLevel, RenewalFlg, EndEvent1, EndEvent2, EndEvent3, EndEvent4, EndEvent5, EndEvent6, EndEvent7, EndEvent8, EndEvent9, EndEvent10, EndEvent11, EndEvent12, EndEvent13, EndEvent14, EndEvent15, EndEvent16, EndEvent17, EndEvent18, EndEvent19, EndEvent20, EndEvent21, EndEvent22, EndEvent23, EndEvent24, EndEvent25, EndEvent26, EndEvent27, EndEvent28, EndEvent29, EndEvent30, EndEvent31, EndEvent32, NowEvent1, NowEvent2, NowEvent3, NowEvent4, NowEvent5, NowEvent6, NowEvent7, NowEvent8, NowEvent9, NowEvent10, NowEvent11, NowEvent12, NowEvent13, NowEvent14, NowEvent15, NowEvent16, NowEvent17, NowEvent18, NowEvent19, NowEvent20, NowEvent21, NowEvent22, NowEvent23, NowEvent24, NowEvent25, NowEvent26, NowEvent27, NowEvent28, NowEvent29, NowEvent30, NowEvent31, NowEvent32, Recipe1, Recipe2, Recipe3, Recipe4, Recipe5, Recipe6, Recipe7, Recipe8, Recipe9, Recipe10, Recipe11, Recipe12, Recipe13, Recipe14, Recipe15, Recipe16, Recipe17, Recipe18, Recipe19, Recipe20, Recipe21, Recipe22, Recipe23, Recipe24, Recipe25, Recipe26, Recipe27, Recipe28, Recipe29, Recipe30, Recipe31, Recipe32, Recipe33, Recipe34, Recipe35, Recipe36, Recipe37, Recipe38, Recipe39, Recipe40, Recipe41, Recipe42, Recipe43, Recipe44, Recipe45, Recipe46, Recipe47, Recipe48, Recipe49, Recipe50, Recipe51, Recipe52, Recipe53, Recipe54, Recipe55, Recipe56, Recipe57, Recipe58, Recipe59, Recipe60, Recipe61, Recipe62, Recipe63, Recipe64, Album1, Album2, Album3, Album4, Album5, Album6, Album7, Album8, Album9, Album10, Album11, Album12, Album13, Album14, Album15, Album16, Album17, Album18, Album19, Album20, Album21, Album22, Album23, Album24, Album25, Album26, Album27, Album28, Album29, Album30, Album31, Album32, MaxPoolPetHaveLimit, MaxPoolItemHaveLimit, DuelPoint, PopupNameColor, Position, Debugger, DungeonClr_1, DungeonClr_2, DungeonClr_3, LastSaveTime, RankDownFlg, Penalty, LoginPoint, FeverResetTime, FeverHaveTime, HouseId, HouseLimit, TimeOutDungeonId, TimeOutServerNumber, OriginalImageNumber, Name, OwnTitle, CdKey, DataFlg1, PetSeqNo1, PetSeqNo2, PetSeqNo3, PetSeqNo4, PetSeqNo5, Title1, TitleMakeId1, Title2, TitleMakeId2, Title3, TitleMakeId3, Title4, TitleMakeId4, Title5, TitleMakeId5, Title6, TitleMakeId6, Title7, TitleMakeId7, Title8, TitleMakeId8, Title9, TitleMakeId9, Title10, TitleMakeId10, Title11, TitleMakeId11, Title12, TitleMakeId12, Title13, TitleMakeId13, Title14, TitleMakeId14, Title15, TitleMakeId15, Title16, TitleMakeId16, Title17, TitleMakeId17, Title18, TitleMakeId18, Title19, TitleMakeId19, Title20, TitleMakeId20, Title21, TitleMakeId21, Title22, TitleMakeId22, Title23, TitleMakeId23, Title24, TitleMakeId24, guildID, titleID, sequence, closenessMonster0, closenessMonster1, closenessMonster2, sortType, globalFlag1, globalFlag2, globalFlag3, globalFlag4, globalFlag5, globalFlag6, globalFlag7, globalFlag8, globalFlag9, globalFlag10, globalFlag11, globalFlag12, globalFlag13, globalFlag14, globalFlag15, globalFlag16, Title25, TitleMakeId25, Title26, TitleMakeId26, Title27, TitleMakeId27, Title28, TitleMakeId28, Title29, TitleMakeId29, Title30, TitleMakeId30, Title31, TitleMakeId31, Title32, TitleMakeId32, Title33, TitleMakeId33, Title34, TitleMakeId34, Title35, TitleMakeId35, Title36, TitleMakeId36, Title37, TitleMakeId37, Title38, TitleMakeId38, Title39, TitleMakeId39, Title40, TitleMakeId40, Title41, TitleMakeId41, Title42, TitleMakeId42, Title43, TitleMakeId43, Title44, TitleMakeId44, Title45, TitleMakeId45, Title46, TitleMakeId46, Title47, TitleMakeId47, Title48, TitleMakeId48, Title49, TitleMakeId49, Title50, TitleMakeId50, Title51, TitleMakeId51, Title52, TitleMakeId52, Title53, TitleMakeId53, Title54, TitleMakeId54, Title55, TitleMakeId55, Title56, TitleMakeId56, Title57, TitleMakeId57, Title58, TitleMakeId58, Title59, TitleMakeId59, Title60, TitleMakeId60, Title61, TitleMakeId61, Title62, TitleMakeId62, Title63, TitleMakeId63, Title64, TitleMakeId64, globalFlagT1, globalFlagT2, globalFlagT3, globalFlagT4, globalFlagT5, globalFlagT6, globalFlagT7, globalFlagT8  from tbl_character WHERE CdKey=? and RegistNumber=?";
    cg_character_snapshot *snapshot = NULL;
    cg_database_statement *query = NULL;
    size_t i;
    int result;

    if (database == NULL || cdkey == NULL || out == NULL) return 0;
    if (cg_database_prepare(database, sql, &query) != CG_DATABASE_OK) return 0;
    if (cg_database_bind_text(query, 1, cdkey, -1) != CG_DATABASE_OK ||
        cg_database_bind_int(query, 2, registration) != CG_DATABASE_OK ||
        cg_database_step(query) != CG_DATABASE_ROW || cg_database_column_count(query) != 431) goto failed;
    snapshot = calloc(1, sizeof(*snapshot));
    if (snapshot == NULL) goto failed;
    snapshot->values = calloc(431, sizeof(*snapshot->values));
    snapshot->lengths = calloc(431, sizeof(*snapshot->lengths));
    if (snapshot->values == NULL || snapshot->lengths == NULL) goto failed;
    snapshot->count = 431;
    for (i = 0; i < snapshot->count; ++i) {
        const unsigned char *value;
        int length;

        if (cg_database_column_type(query, (int)i) == CG_DATABASE_NULL) continue;
        value = cg_database_column_text(query, (int)i);
        length = cg_database_column_bytes(query, (int)i);
        if (value == NULL || length < 0) goto failed;
        snapshot->values[i] = malloc((size_t)length + 1);
        if (snapshot->values[i] == NULL) goto failed;
        memcpy(snapshot->values[i], value, (size_t)length);
        snapshot->values[i][length] = '\0';
        snapshot->lengths[i] = (size_t)length;
    }
    result = cg_database_step(query);
    if (result != CG_DATABASE_DONE) goto failed;
    cg_database_finalize(query);
    *out = snapshot;
    return 1;

failed:
    cg_database_finalize(query);
    cg_character_snapshot_free(snapshot);
    return 0;
}
