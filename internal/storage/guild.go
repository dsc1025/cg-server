package storage

import (
	"context"
	"database/sql"
	"fmt"
	"strings"

	"github.com/dsc1025/cg-server/internal/character"
)

type GuildRequest struct {
	Leader                                                        character.Key
	Server, Limit, Sequence, RoomType, Created, LastAccess, Floor int32
	Name, Room                                                    string
	Titles                                                        [32]string
	Permissions                                                   [32]int32
}

func guildRange(server, limit int32) (int32, int32, error) {
	if server < 0 || server > (1<<31-1-9999)/10000 || limit <= 0 {
		return 0, 0, ErrConflict
	}
	return server*10000 + 1, server*10000 + min(limit, 5000)*2 - 1, nil
}
func (s *Store) CreateGuild(ctx context.Context, g GuildRequest) (int32, error) {
	lo, hi, e := guildRange(g.Server, g.Limit)
	if e != nil || g.Sequence < 0 {
		return 0, ErrConflict
	}
	id := lo
	e = s.transaction(ctx, func(tx *sql.Tx) error {
		var count int32
		if err := tx.QueryRowContext(ctx, "SELECT COUNT(*) FROM tbl_guild WHERE serverNumber=? FOR UPDATE", g.Server).Scan(&count); err != nil {
			return err
		}
		if count >= g.Limit {
			return ErrConflict
		}
		rows, err := tx.QueryContext(ctx, "SELECT guildID FROM tbl_guild WHERE guildID BETWEEN ? AND ? UNION SELECT guildID FROM tbl_character WHERE guildID BETWEEN ? AND ? UNION SELECT guildID FROM tbl_guild_dissolution WHERE guildID BETWEEN ? AND ? AND reviewStatus IN (0,2) ORDER BY guildID", lo, hi, lo, hi, lo, hi)
		if err != nil {
			return err
		}
		defer rows.Close()
		for rows.Next() {
			var n int32
			if err = rows.Scan(&n); err != nil {
				return err
			}
			if n == id {
				id++
			}
		}
		if err = rows.Err(); err != nil {
			return err
		}
		if id > hi {
			return ErrConflict
		}
		a, r := g.Leader.Account, g.Leader.Registration
		cols := "guildID,CdKey,RegistNumber,serverNumber,roomType,guildName,roomName,createTime,lastAccess,titleName0,commition0,floorID"
		args := []any{id, a, r, g.Server, g.RoomType, g.Name, g.Room, g.Created, g.LastAccess, g.Titles[0], 31, g.Floor}
		for i := 1; i < 32; i++ {
			cols += fmt.Sprintf(",titleName%d,commition%d", i, i)
			args = append(args, g.Titles[i], g.Permissions[i])
		}
		if err = one(ctx, tx, "INSERT INTO tbl_guild ("+cols+") VALUES (?"+strings.Repeat(",?", len(args)-1)+")", args...); err != nil {
			return err
		}
		for room := 0; room < 3; room++ {
			if err = one(ctx, tx, "INSERT INTO tbl_guildmonster (guildID,roomNumber,CdKey,RegistNumber,isUse) VALUES (?,?,?,?,0)", id, room, a, r); err != nil {
				return err
			}
		}
		return one(ctx, tx, "UPDATE tbl_character SET guildID=?,titleID=0,sequence=?,closenessMonster0=0,closenessMonster1=0,closenessMonster2=0,sortType=0 WHERE CdKey=? AND RegistNumber=? AND guildID=-1", id, g.Sequence, a, r)
	})
	if e != nil {
		return 0, e
	}
	return id, nil
}

type Review struct{ Operation, GlobalID, LastAccess, Status int32 }

func (s *Store) LoadReviews(ctx context.Context, server int32) ([]Review, error) {
	rows, e := s.db.QueryContext(ctx, "SELECT operationID,globalID,lastAccess,reviewStatus FROM tbl_guild_dissolution WHERE operationID IN (SELECT MAX(operationID) FROM tbl_guild_dissolution WHERE globalID>=1000000*? AND globalID<1000000*(?+1) GROUP BY globalID)", server, server)
	if e != nil {
		return nil, e
	}
	defer rows.Close()
	var out []Review
	for rows.Next() {
		var r Review
		if e = rows.Scan(&r.Operation, &r.GlobalID, &r.LastAccess, &r.Status); e != nil {
			return nil, e
		}
		out = append(out, r)
	}
	if e = rows.Err(); e != nil {
		return nil, e
	}
	return out, nil
}
func (s *Store) FinishReview(ctx context.Context, r Review) (int32, error) {
	if r.Operation <= 0 || r.Status < 1 || r.Status > 2 {
		return 0, ErrConflict
	}
	e := s.transaction(ctx, func(tx *sql.Tx) error {
		if r.Status == 1 {
			var conflict bool
			if err := tx.QueryRowContext(ctx, "SELECT EXISTS(SELECT 1 FROM tbl_guild WHERE guildID=?) OR EXISTS(SELECT 1 FROM tbl_guild_dissolution WHERE globalID=? AND lastAccess=? AND operationID<>?)", r.GlobalID%1000000, r.GlobalID, r.LastAccess, r.Operation).Scan(&conflict); err != nil {
				return err
			}
			if conflict {
				r.Status = 2
			}
		}
		return one(ctx, tx, "UPDATE tbl_guild_dissolution SET reviewStatus=? WHERE operationID=? AND globalID=? AND lastAccess=? AND reviewStatus=0", r.Status, r.Operation, r.GlobalID, r.LastAccess)
	})
	if e != nil {
		return 0, e
	}
	return r.Status, nil
}
