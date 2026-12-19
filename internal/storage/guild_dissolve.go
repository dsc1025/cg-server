package storage

import (
	"context"
	"database/sql"
	"errors"
	"fmt"
	"math"

	"github.com/dsc1025/cg-server/internal/character"
)

const (
	ReviewPending int32 = iota
	ReviewMatched
	ReviewConflict
)

func NewGuildReview(server, id, lastAccess int32) (Review, bool) {
	global := int64(server)*1000000 + int64(id)
	if server < 0 || id < 0 || id >= 1000000 || global > math.MaxInt32 {
		return Review{}, false
	}
	return Review{GlobalID: int32(global), LastAccess: lastAccess}, true
}

var guildDissolveSQL = [...]string{
	"REPLACE INTO tbl_guild_bak SELECT * FROM tbl_guild WHERE guildID=?",
	"REPLACE INTO tbl_guildmonster_bak SELECT * FROM tbl_guildmonster WHERE guildID=?",
	"DELETE FROM tbl_guild WHERE guildID=? AND serverNumber=? AND CdKey=? AND RegistNumber=? AND lastAccess=? AND NOT EXISTS(SELECT 1 FROM tbl_guild_dissolution WHERE guildID=? AND reviewStatus IN (0,2))",
	"DELETE FROM tbl_guildmonster WHERE guildID=?",
	"DELETE FROM tbl_guilditemboxpet_bak WHERE guildID=?",
	"REPLACE INTO tbl_guilditemboxpet_bak SELECT * FROM tbl_guilditemboxpet WHERE guildID=?",
	"DELETE FROM tbl_guilditemboxpet WHERE guildID=?",
	"DELETE FROM tbl_guilditembox_bak WHERE GuildId=?",
	"REPLACE INTO tbl_guilditembox_bak SELECT * FROM tbl_guilditembox WHERE GuildId=?",
	"DELETE FROM tbl_guilditembox WHERE GuildId=?",
	"UPDATE tbl_character SET guildID=-1,titleID=-1,sequence=-1,closenessMonster0=0,closenessMonster1=0,closenessMonster2=0,sortType=0 WHERE guildID=?",
}

func (s *Store) DissolveGuild(ctx context.Context, r Review, leader character.Key) (Review, error) {
	if r.Operation != 0 || r.Status != ReviewPending || r.GlobalID < 0 || leader.Account == "" {
		return Review{}, ErrConflict
	}
	id, server := r.GlobalID%1000000, r.GlobalID/1000000
	err := s.transaction(ctx, func(tx *sql.Tx) error {
		for i, query := range guildDissolveSQL {
			var err error
			if i == 2 {
				err = one(ctx, tx, query, id, server, leader.Account, leader.Registration, r.LastAccess, id)
			} else {
				_, err = tx.ExecContext(ctx, query, id)
			}
			if err != nil {
				return fmt.Errorf("guild dissolution step %d: %w", i, err)
			}
		}
		if err := one(ctx, tx, "INSERT INTO tbl_guild_dissolution (guildID,globalID,lastAccess) VALUES (?,?,?)", id, r.GlobalID, r.LastAccess); err != nil {
			return err
		}
		if err := tx.QueryRowContext(ctx, "SELECT LAST_INSERT_ID()").Scan(&r.Operation); err != nil {
			return err
		}
		if r.Operation <= 0 {
			return ErrConflict
		}
		return nil
	})
	if err != nil {
		// A lost COMMIT acknowledgement permits a fresh read, never a second delete.
		if errors.Is(err, ErrUncertain) && r.Operation > 0 {
			if status, check := s.CheckGuildReview(ctx, r); check == nil && status == ReviewMatched {
				return r, nil
			}
		}
		return Review{}, err
	}
	return r, nil
}

// CheckGuildReview compares a specific operation to its independent backup.
// Absence of a backup is not evidence of successful dissolution.
func (s *Store) CheckGuildReview(ctx context.Context, r Review) (int32, error) {
	if r.Operation <= 0 || r.GlobalID < 0 {
		return ReviewPending, ErrConflict
	}
	const query = "SELECT d.guildID,d.globalID,d.lastAccess,b.lastAccess,EXISTS(SELECT 1 FROM tbl_guild g WHERE g.guildID=d.guildID),EXISTS(SELECT 1 FROM tbl_guild_dissolution x WHERE x.globalID=d.globalID AND x.lastAccess=d.lastAccess AND x.operationID<>d.operationID) FROM tbl_guild_dissolution d LEFT JOIN tbl_guild_bak b ON b.guildID=d.guildID AND b.serverNumber=? WHERE d.operationID=?"
	var id, global, last int32
	var backup sql.NullInt32
	var active, duplicate bool
	err := s.db.QueryRowContext(ctx, query, r.GlobalID/1000000, r.Operation).Scan(&id, &global, &last, &backup, &active, &duplicate)
	if errors.Is(err, sql.ErrNoRows) {
		return ReviewPending, nil
	}
	if err != nil {
		return ReviewPending, err
	}
	if active || duplicate || id != r.GlobalID%1000000 || global != r.GlobalID || last != r.LastAccess {
		return ReviewConflict, nil
	}
	if !backup.Valid {
		return ReviewPending, nil
	}
	if backup.Int32 != last {
		return ReviewConflict, nil
	}
	return ReviewMatched, nil
}
