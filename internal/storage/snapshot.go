package storage

import (
	"context"
	"database/sql"
	"strings"

	"github.com/dsc1025/cg-server/internal/character"
)

const mainColumns = "`WhichType`,`BaseImageNumber`,`BaseBaseImageNumber`,`MapId`,`Floor`,`X`,`Y`,`Dir`,`Lv`,`Hp`,`ForcePoint`," +
	"`Vital`,`Str`,`Tough`,`Quick`,`Magic`,`Luck`,`Tribe`,`Attrib_Earth`,`Attrib_Water`,`Attrib_Fire`,`Attrib_Wind`," +
	"`Poison`,`Sleep`,`Stone`,`Drunk`,`Confusion`,`Amnesia`,`Critical`,`Counter`,`HitRate`,`Avoid`,`ItemLimit`," +
	"`HaveSkillLimit`,`DeadCount`,`DamageCount`,`KillPetCount`,`LastTimeSetLuck`,`Injury`,`WalkInterval`," +
	"`LoopInterval`,`Exp`,`LevelUpPoint`,`ImageType`,`NameColor`,`AllocPoint`,`EatTime`,`ThankFlower`," +
	"`DataPlaceNumber`,`RegistNumber`,`MainJob`,`JobRank`,`JobAncestry`,`FaceImageNumber`,`Gold`,`Crystal`," +
	"`PoolGold`,`Power`,`Dex`,`Intelligence`,`Charm`,`Fame`,`IndexOfEqTitle`,`SavePoint`,`DefaultPet`,`ChatVolume`," +
	"`HelpPoint`,`LoginCount`,`TalkCount`,`GetPetCount`,`SendMailCount`,`MergeItemCount`,`WalkCount`,`DeadPetCount`," +
	"`ResurrectPetCount`,`HealPetCount`,`CaptureCount`,`OtherFlg`,`FameGetValue`,`FameGetTime`,`FameAutoDownTime`," +
	"`SickLevel`,`RenewalFlg`,`EndEvent1`,`EndEvent2`,`EndEvent3`,`EndEvent4`,`EndEvent5`,`EndEvent6`,`EndEvent7`," +
	"`EndEvent8`,`EndEvent9`,`EndEvent10`,`EndEvent11`,`EndEvent12`,`EndEvent13`,`EndEvent14`,`EndEvent15`," +
	"`EndEvent16`,`EndEvent17`,`EndEvent18`,`EndEvent19`,`EndEvent20`,`EndEvent21`,`EndEvent22`,`EndEvent23`," +
	"`EndEvent24`,`EndEvent25`,`EndEvent26`,`EndEvent27`,`EndEvent28`,`EndEvent29`,`EndEvent30`,`EndEvent31`," +
	"`EndEvent32`,`NowEvent1`,`NowEvent2`,`NowEvent3`,`NowEvent4`,`NowEvent5`,`NowEvent6`,`NowEvent7`,`NowEvent8`," +
	"`NowEvent9`,`NowEvent10`,`NowEvent11`,`NowEvent12`,`NowEvent13`,`NowEvent14`,`NowEvent15`,`NowEvent16`," +
	"`NowEvent17`,`NowEvent18`,`NowEvent19`,`NowEvent20`,`NowEvent21`,`NowEvent22`,`NowEvent23`,`NowEvent24`," +
	"`NowEvent25`,`NowEvent26`,`NowEvent27`,`NowEvent28`,`NowEvent29`,`NowEvent30`,`NowEvent31`,`NowEvent32`," +
	"`Recipe1`,`Recipe2`,`Recipe3`,`Recipe4`,`Recipe5`,`Recipe6`,`Recipe7`,`Recipe8`,`Recipe9`,`Recipe10`," +
	"`Recipe11`,`Recipe12`,`Recipe13`,`Recipe14`,`Recipe15`,`Recipe16`,`Recipe17`,`Recipe18`,`Recipe19`,`Recipe20`," +
	"`Recipe21`,`Recipe22`,`Recipe23`,`Recipe24`,`Recipe25`,`Recipe26`,`Recipe27`,`Recipe28`,`Recipe29`,`Recipe30`," +
	"`Recipe31`,`Recipe32`,`Recipe33`,`Recipe34`,`Recipe35`,`Recipe36`,`Recipe37`,`Recipe38`,`Recipe39`,`Recipe40`," +
	"`Recipe41`,`Recipe42`,`Recipe43`,`Recipe44`,`Recipe45`,`Recipe46`,`Recipe47`,`Recipe48`,`Recipe49`,`Recipe50`," +
	"`Recipe51`,`Recipe52`,`Recipe53`,`Recipe54`,`Recipe55`,`Recipe56`,`Recipe57`,`Recipe58`,`Recipe59`,`Recipe60`," +
	"`Recipe61`,`Recipe62`,`Recipe63`,`Recipe64`,`Album1`,`Album2`,`Album3`,`Album4`,`Album5`,`Album6`,`Album7`," +
	"`Album8`,`Album9`,`Album10`,`Album11`,`Album12`,`Album13`,`Album14`,`Album15`,`Album16`,`Album17`,`Album18`," +
	"`Album19`,`Album20`,`Album21`,`Album22`,`Album23`,`Album24`,`Album25`,`Album26`,`Album27`,`Album28`,`Album29`," +
	"`Album30`,`Album31`,`Album32`,`MaxPoolPetHaveLimit`,`MaxPoolItemHaveLimit`,`DuelPoint`,`PopupNameColor`," +
	"`Position`,`Debugger`,`DungeonClr_1`,`DungeonClr_2`,`DungeonClr_3`,`LastSaveTime`,`RankDownFlg`,`Penalty`," +
	"`LoginPoint`,`FeverResetTime`,`FeverHaveTime`,`HouseId`,`HouseLimit`,`TimeOutDungeonId`,`TimeOutServerNumber`," +
	"`OriginalImageNumber`,`Name`,`OwnTitle`,`CdKey`,`DataFlg1`,`PetSeqNo1`,`PetSeqNo2`,`PetSeqNo3`,`PetSeqNo4`," +
	"`PetSeqNo5`,`Title1`,`TitleMakeId1`,`Title2`,`TitleMakeId2`,`Title3`,`TitleMakeId3`,`Title4`,`TitleMakeId4`," +
	"`Title5`,`TitleMakeId5`,`Title6`,`TitleMakeId6`,`Title7`,`TitleMakeId7`,`Title8`,`TitleMakeId8`,`Title9`," +
	"`TitleMakeId9`,`Title10`,`TitleMakeId10`,`Title11`,`TitleMakeId11`,`Title12`,`TitleMakeId12`,`Title13`," +
	"`TitleMakeId13`,`Title14`,`TitleMakeId14`,`Title15`,`TitleMakeId15`,`Title16`,`TitleMakeId16`,`Title17`," +
	"`TitleMakeId17`,`Title18`,`TitleMakeId18`,`Title19`,`TitleMakeId19`,`Title20`,`TitleMakeId20`,`Title21`," +
	"`TitleMakeId21`,`Title22`,`TitleMakeId22`,`Title23`,`TitleMakeId23`,`Title24`,`TitleMakeId24`,`guildID`," +
	"`titleID`,`sequence`,`closenessMonster0`,`closenessMonster1`,`closenessMonster2`,`sortType`,`globalFlag1`," +
	"`globalFlag2`,`globalFlag3`,`globalFlag4`,`globalFlag5`,`globalFlag6`,`globalFlag7`,`globalFlag8`," +
	"`globalFlag9`,`globalFlag10`,`globalFlag11`,`globalFlag12`,`globalFlag13`,`globalFlag14`,`globalFlag15`," +
	"`globalFlag16`,`Title25`,`TitleMakeId25`,`Title26`,`TitleMakeId26`,`Title27`,`TitleMakeId27`,`Title28`," +
	"`TitleMakeId28`,`Title29`,`TitleMakeId29`,`Title30`,`TitleMakeId30`,`Title31`,`TitleMakeId31`,`Title32`," +
	"`TitleMakeId32`,`Title33`,`TitleMakeId33`,`Title34`,`TitleMakeId34`,`Title35`,`TitleMakeId35`,`Title36`," +
	"`TitleMakeId36`,`Title37`,`TitleMakeId37`,`Title38`,`TitleMakeId38`,`Title39`,`TitleMakeId39`,`Title40`," +
	"`TitleMakeId40`,`Title41`,`TitleMakeId41`,`Title42`,`TitleMakeId42`,`Title43`,`TitleMakeId43`,`Title44`," +
	"`TitleMakeId44`,`Title45`,`TitleMakeId45`,`Title46`,`TitleMakeId46`,`Title47`,`TitleMakeId47`,`Title48`," +
	"`TitleMakeId48`,`Title49`,`TitleMakeId49`,`Title50`,`TitleMakeId50`,`Title51`,`TitleMakeId51`,`Title52`," +
	"`TitleMakeId52`,`Title53`,`TitleMakeId53`,`Title54`,`TitleMakeId54`,`Title55`,`TitleMakeId55`,`Title56`," +
	"`TitleMakeId56`,`Title57`,`TitleMakeId57`,`Title58`,`TitleMakeId58`,`Title59`,`TitleMakeId59`,`Title60`," +
	"`TitleMakeId60`,`Title61`,`TitleMakeId61`,`Title62`,`TitleMakeId62`,`Title63`,`TitleMakeId63`,`Title64`," +
	"`TitleMakeId64`,`globalFlagT1`,`globalFlagT2`,`globalFlagT3`,`globalFlagT4`,`globalFlagT5`,`globalFlagT6`," +
	"`globalFlagT7`,`globalFlagT8`"
const byKey = " WHERE CdKey=? AND RegistNumber=?"

func scanCells(src interface{ Scan(...any) error }, cells []Cell) error {
	values := make([]sql.NullString, len(cells))
	args := make([]any, len(cells))
	for i := range args {
		args[i] = &values[i]
	}
	if err := src.Scan(args...); err != nil {
		return err
	}
	for i, v := range values {
		cells[i] = Cell{v.String, v.Valid}
	}
	return nil
}
func bindings(cells []Cell) []any {
	out := make([]any, len(cells))
	for i, c := range cells {
		if c.Valid {
			out[i] = c.Text
		}
	}
	return out
}
func placeholders(n int) string { return "(?" + strings.Repeat(",?", n-1) + ")" }
func (r *CharacterRow) matches(k character.Key) error {
	s, err := r.Decode()
	if err != nil {
		return err
	}
	if !r[49].Valid || k.Account == "" || s.CDKey != string(k.Account) || r[265].Text != s.CDKey || s.Registration != k.Registration {
		return ErrConflict
	}
	return nil
}
func loadMain(ctx context.Context, tx *sql.Tx, k character.Key) (CharacterRow, error) {
	var r CharacterRow
	if err := scanCells(tx.QueryRowContext(ctx, "SELECT "+mainColumns+" FROM tbl_character"+byKey, k.Account, k.Registration), r[:]); err != nil {
		return CharacterRow{}, err
	}
	if err := r.matches(k); err != nil {
		return CharacterRow{}, err
	}
	return r, nil
}
func replaceMain(ctx context.Context, tx *sql.Tx, k character.Key, r CharacterRow) error {
	if err := r.matches(k); err != nil {
		return err
	}
	_, err := tx.ExecContext(ctx, "REPLACE INTO tbl_character ("+mainColumns+") VALUES "+placeholders(len(r)), bindings(r[:])...)
	return err
}
