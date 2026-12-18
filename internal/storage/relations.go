package storage

import (
	"context"
	"database/sql"
	"github.com/dsc1025/cg-server/internal/character"
	"strconv"
	"unicode/utf8"
)

const addressbookColumns = "`CdKey`,`RegistNumber`,`DataPlaceNumber`,`Level`,`GraphicNo`,`RegistSeqNumber`,`ToRegistNumber`,`ToCdKey`," +
	"`CharName`,`OwnTitle`,`ToGuildID`,`ToGuildTitleID`"
const itemColumns = "`Id`,`BaseImageNumber`,`Cost`,`Type`,`OtherFlg`,`EquipBothHand`,`AbleUseField`,`AbleUseBattle`,`Target`," +
	"`Remain`,`MaxRemain`,`Level`,`BaseFailedProb`,`MaxDurability`,`AttackNum_Min`,`AttackNum_Max`," +
	"`AbleEffectBetweenHave`,`ModifyModFlg`,`ModifyAttack`,`ModifyDefence`,`ModifyAgility`,`ModifyMagic`," +
	"`ModifyRecovery`,`ModifyCritical`,`ModifyCounter`,`ModifyHitRate`,`ModifyAvoid`,`ModifyHp`,`ModifyForcePoint`," +
	"`ModifyLuck`,`ModifyCharisma`,`ModifyCharm`,`ModifyAttrib`,`ModifyAttrib2`,`ModifyAttribValue`," +
	"`ModifyAttribValue2`,`ModifyStamina`,`ModifyDex`,`ModifyIntelligence`,`Poison`,`Sleep`,`Stone`,`Drunk`," +
	"`Confusion`,`Amnesia`,`SpecialEffect`,`SpecialEffectValue`,`SpecialEffectValue2`,`Material_Weapon`," +
	"`Material_Armour`,`Material_Accessory`,`UseAction`,`DropAtLogout`,`VanishatDrop`,`CanPetMail`,`Rss`,`CanSell`," +
	"`Explanation1`,`Explanation2`,`LeakedProb`,`RareFlg`,`InboxFlg`,`PutTime`,`LeakLevel`,`MergeFlg`,`Durability`," +
	"`SellUnit`,`CreateTime`,`TimeLimit`,`EndTime`,`Var1`,`Var2`,`Var3`,`Var4`,`Adm`,`RoomX`,`RoomY`,`FirstName`," +
	"`TrueName`,`Memo`,`Argument`,`RenameCdKey`,`InitFunc`,`WatchFunc`,`UseFunc`,`AttachFunc`,`DetachFunc`," +
	"`DropFunc`,`PrePickUpFunc`,`PickUpFunc`,`IsPoolItem`,`CdKey`,`RegistNumber`,`ItemDataPlaceNumber`," +
	"`MonsterAttrib`,`Weight`"
const petColumns = "`WhichType`,`BaseImageNumber`,`BaseBaseImageNumber`,`MapId`,`Floor`,`X`,`Y`,`Dir`,`Lv`,`Hp`,`ForcePoint`," +
	"`Vital`,`Str`,`Tough`,`Dex`,`Magic`,`Luck`,`Tribe`,`Attrib_Earth`,`Attrib_Water`,`Attrib_Fire`,`Attrib_Wind`," +
	"`Poison`,`Sleep`,`Stone`,`Drunk`,`Confusion`,`Amnesia`,`Critical`,`Counter`,`HitRate`,`Avoid`,`ItemLimit`," +
	"`HaveSkillLimit`,`DeadCount`,`DamageCount`,`KillPetCount`,`LastTimeSetLuck`,`Injury`,`WalkInterval`," +
	"`LoopInterval`,`Exp`,`LevelUpPoint`,`ImageType`,`NameColor`,`AllocPoint`,`EatTime`,`ThankFlower`," +
	"`OwnerRegistNumber`,`Size`,`ModLoyalty`,`VariableLoyalty`,`Slot`,`PetGetLv`,`Rare`,`PutPetTime`,`MailMode`," +
	"`PetMailBufIndex`,`PetMailIdleTime`,`PetMailFromMapId`,`PetMailFromFloor`,`PetMailFromX`,`PetMailFromY`," +
	"`PetMailEffect`,`PetSendMailCount`,`PetMailDropItemFlg`,`ResurrectedCount`,`PetRank`,`LevelupRandomPattern`," +
	"`PetId`,`DepartureBattleStatus`,`RoomX`,`RoomY`,`PetSkill1`,`PetSkill2`,`PetSkill3`,`PetSkill4`,`PetSkill5`," +
	"`PetSkill6`,`PetSkill7`,`PetSkill8`,`PetSkill9`,`PetSkill10`,`PetSkillSeqNo1`,`PetSkillSeqNo2`," +
	"`PetSkillSeqNo3`,`PetSkillSeqNo4`,`PetSkillSeqNo5`,`PetSkillSeqNo6`,`PetSkillSeqNo7`,`PetSkillSeqNo8`," +
	"`PetSkillSeqNo9`,`PetSkillSeqNo10`,`Name`,`UserPetName`,`NamedCdKey`,`OwnerCdKey`,`OwnerCharName`,`IsPoolPet`," +
	"`CdKey`,`RegistNumber`,`PetDataPlaceNumber`,`DataFlg1`,`MaxWeight`,`UUID`,`A_VIT`,`A_STR`,`A_DEF`,`A_DEX`," +
	"`A_MAG`"
const skillColumns = "`CdKey`,`RegistNumber`,`SkillNum`,`SkillId`,`SkillLevel`,`SkillExp`,`SeqNo`"

type Limits struct{ Skills, Bag, BankItems, BankPets int }
type relation struct {
	table, columns              string
	width, account, place, pool int
	rows                        *Rows
}

func (b *Bundle) relations() []relation {
	return []relation{
		{"tbl_skill", skillColumns, 7, 0, 2, -1, &b.Skills},
		{"tbl_addressbook", addressbookColumns, 12, 0, 2, -1, &b.Contacts},
		{"tbl_pet", petColumns, 110, 99, 101, 98, &b.Pets},
		{"tbl_item", itemColumns, 96, 91, 93, 90, &b.Items},
	}
}
func number(c Cell) (int, error) {
	if !c.Valid {
		return 0, ErrConflict
	}
	v, e := strconv.ParseInt(c.Text, 10, 32)
	if e != nil {
		return 0, ErrConflict
	}
	return int(v), nil
}

type slot struct{ pool, place int }

func (r relation) position(row []Cell) (slot, error) {
	if len(row) != r.width {
		return slot{}, ErrConflict
	}
	p, e := number(row[r.place])
	if e != nil || p < 0 {
		return slot{}, ErrConflict
	}
	pool := 0
	if r.pool >= 0 {
		pool, e = number(row[r.pool])
		if e != nil {
			return slot{}, e
		}
		if r.pool == 90 && pool < 0 {
			pool = 0
		}
	}
	return slot{pool, p}, nil
}
func (r relation) validate(row []Cell, k character.Key) error {
	reg, e := number(row[r.account+1])
	if e != nil || reg != int(k.Registration) || row[r.account] != (Cell{string(k.Account), true}) {
		return ErrConflict
	}
	for i, c := range row {
		if !c.Valid {
			continue
		}
		text := i == r.account || r.width == 12 && i >= 7 && i <= 9 || r.width == 110 && (i >= 93 && i <= 97 || i == 104) || r.width == 96 && i >= 77 && i <= 89
		if text {
			limit := 32
			if r.width == 110 && i == 104 {
				limit = 200
			}
			if !utf8.ValidString(c.Text) || utf8.RuneCountInString(c.Text) > limit {
				return ErrConflict
			}
		} else if _, e := number(c); e != nil {
			return e
		}
	}
	return nil
}
func (b *Bundle) Validate(k character.Key, l Limits) error {
	if e := b.Main.matches(k); e != nil {
		return e
	}
	pets := map[slot]bool{}
	for _, r := range b.relations() {
		seen := map[slot]bool{}
		for _, row := range *r.rows {
			s, e := r.position(row)
			if e != nil || seen[s] || r.validate(row, k) != nil {
				return ErrConflict
			}
			seen[s] = true
			limit := 0
			switch r.table {
			case "tbl_skill":
				limit = l.Skills
			case "tbl_addressbook":
				limit = 60
			case "tbl_pet":
				switch s.pool {
				case 0, 2:
					limit = 5
				case 1:
					limit = l.BankPets
				}
				pets[s] = true
			case "tbl_item":
				switch s.pool {
				case 0:
					limit = l.Bag
				case 1:
					limit = l.BankItems
				case 2:
					limit = 20
				case 20, 25, 40:
					base := s.pool * 100
					offset := s.place - base
					owner := 0
					if s.pool == 25 {
						owner = 1
					} else if s.pool == 40 {
						owner = 2
					}
					if offset < 0 || offset%10 >= 5 || !pets[slot{owner, offset / 10}] {
						return ErrConflict
					}
					continue
				}
			}
			if s.place >= limit {
				return ErrConflict
			}
		}
	}
	return nil
}
func (r relation) load(ctx context.Context, tx *sql.Tx, k character.Key) error {
	rows, e := tx.QueryContext(ctx, "SELECT "+r.columns+" FROM "+r.table+byKey, k.Account, k.Registration)
	if e != nil {
		return e
	}
	defer rows.Close()
	for rows.Next() {
		cells := make([]Cell, r.width)
		if e = scanCells(rows, cells); e != nil {
			return e
		}
		*r.rows = append(*r.rows, cells)
	}
	return rows.Err()
}
func (b *Bundle) replace(ctx context.Context, tx *sql.Tx, k character.Key) error {
	if e := replaceMain(ctx, tx, k, b.Main); e != nil {
		return e
	}
	if guild, err := number(b.Main[320]); err == nil && guild >= 0 {
		if _, e := tx.ExecContext(ctx, "UPDATE tbl_character SET guildID=-1,titleID=-1,sequence=-1,closenessMonster0=0,closenessMonster1=0,closenessMonster2=0,sortType=0"+byKey+" AND EXISTS(SELECT 1 FROM tbl_guild_dissolution d WHERE d.guildID=tbl_character.guildID) AND NOT EXISTS(SELECT 1 FROM tbl_guild g WHERE g.guildID=tbl_character.guildID)", k.Account, k.Registration); e != nil {
			return e
		}
	}
	sets := b.relations()
	sets[2], sets[3] = sets[3], sets[2]
	for _, r := range sets {
		if _, e := tx.ExecContext(ctx, "DELETE FROM "+r.table+byKey, k.Account, k.Registration); e != nil {
			return e
		}
		q := "INSERT INTO " + r.table + " (" + r.columns + ") VALUES " + placeholders(r.width)
		for _, row := range *r.rows {
			if e := one(ctx, tx, q, bindings(row)...); e != nil {
				return e
			}
		}
	}
	return nil
}
func (s *Store) LoadBundle(ctx context.Context, k character.Key, l Limits) (Bundle, error) {
	var b Bundle
	err := s.transaction(ctx, func(tx *sql.Tx) error {
		var e error
		b.Main, e = loadMain(ctx, tx, k)
		if e != nil {
			return e
		}
		return b.loadRelations(ctx, tx, k, l)
	})
	if err != nil {
		return Bundle{}, err
	}
	return b, nil
}
func (b *Bundle) loadRelations(ctx context.Context, tx *sql.Tx, k character.Key, l Limits) error {
	for _, r := range b.relations() {
		if e := r.load(ctx, tx, k); e != nil {
			return e
		}
	}
	return b.Validate(k, l)
}
func EatDeadline(remaining int32, now uint32) int32 {
	if remaining <= 0 {
		return 0
	}
	return int32(now + uint32(remaining))
}
func EatRemaining(deadline int32, now uint32) int32 {
	if deadline <= 0 {
		return 0
	}
	return max(0, int32(uint32(deadline)-now))
}
