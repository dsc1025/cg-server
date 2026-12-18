package storage

import (
	"context"
	"database/sql"
	"errors"
	"github.com/dsc1025/cg-server/internal/character"
	"strconv"
)

func intCell(n int32) Cell { return Cell{strconv.FormatInt(int64(n), 10), true} }
func InitialBundle(s character.State, c character.Crystal) (Bundle, error) {
	if s.WhichType != 1 || s.Name == "" || s.CDKey == "" || c.Fields[0] != 9200 {
		return Bundle{}, ErrConflict
	}
	var row CharacterRow
	for i := range row {
		row[i] = intCell(0)
	}
	for i := 263; i <= 265; i++ {
		row[i] = Cell{"", true}
	}
	row, err := row.Merge(s)
	if err != nil {
		return Bundle{}, err
	}
	item := make([]Cell, 96)
	for i, v := range c.Fields {
		if i >= 77 {
			i += 17
		}
		item[i] = intCell(v)
	}
	for i, v := range c.Text {
		item[77+i] = Cell{v, true}
	}
	item[90], item[91], item[92], item[93] = intCell(0), row[265], row[49], intCell(7)
	b := Bundle{Main: row, Items: Rows{item}, Skills: Rows{}, Contacts: Rows{}, Pets: Rows{}}
	if err = b.Validate(character.Key{Account: character.AccountID(s.CDKey), Registration: s.Registration}, Limits{Bag: int(s.ItemLimit)}); err != nil {
		return Bundle{}, err
	}
	return b, nil
}

var ErrDuplicateName = errors.New("DuplicateCharName")

const sequenceSQL = "SELECT SequenceNumber FROM tbl_user WHERE CdKey=? FOR UPDATE"
const duplicateSQL = "SELECT DataPlaceNumber FROM tbl_character WHERE Name=? LIMIT 1 FOR UPDATE"
const occupiedSQL = "SELECT DataPlaceNumber FROM tbl_character WHERE CdKey=? FOR UPDATE"

func (s *Store) CreateCharacter(ctx context.Context, account character.AccountID, prepared Bundle, now uint32) (int32, error) {
	k := character.Key{Account: account}
	state, err := prepared.Main.Decode()
	if err != nil || state.DataPlaceNumber < 0 || state.DataPlaceNumber > 1 || state.Name == "" || state.WhichType != 1 || len(prepared.Items) != 1 || len(prepared.Skills)+len(prepared.Contacts)+len(prepared.Pets) != 0 {
		return 0, ErrConflict
	}
	if err = prepared.Validate(k, Limits{Bag: int(state.ItemLimit)}); err != nil {
		return 0, err
	}
	b := prepared.clone()
	item := b.Items[0]
	if item[0] != intCell(9200) || item[90] != intCell(0) || item[93] != intCell(7) {
		return 0, ErrConflict
	}
	err = s.transaction(ctx, func(tx *sql.Tx) error {
		var seq int32
		if err := tx.QueryRowContext(ctx, sequenceSQL, account).Scan(&seq); err != nil {
			return err
		}
		var existing int32
		err := tx.QueryRowContext(ctx, duplicateSQL, state.Name).Scan(&existing)
		if err == nil {
			return ErrDuplicateName
		}
		if err != sql.ErrNoRows {
			return err
		}
		rows, err := tx.QueryContext(ctx, occupiedSQL, account)
		if err != nil {
			return err
		}
		defer rows.Close()
		count := 0
		for rows.Next() {
			if err = rows.Scan(&existing); err != nil {
				return err
			}
			count++
			if existing == state.DataPlaceNumber || count >= 2 {
				return ErrConflict
			}
		}
		if err = rows.Err(); err != nil {
			return err
		}
		k.Registration = seq + 1
		b.Main[49], b.Main[252] = intCell(k.Registration), intCell(int32(now))
		item[92] = b.Main[49]
		if err = one(ctx, tx, "UPDATE tbl_user SET SequenceNumber=? WHERE CdKey=?", k.Registration, account); err != nil {
			return err
		}
		if err = one(ctx, tx, "INSERT INTO tbl_character ("+mainColumns+") VALUES "+placeholders(len(b.Main)), bindings(b.Main[:])...); err != nil {
			return err
		}
		return one(ctx, tx, "INSERT INTO tbl_item ("+itemColumns+") VALUES "+placeholders(len(item)), bindings(item)...)
	})
	if err != nil {
		return 0, err
	}
	return k.Registration, nil
}
