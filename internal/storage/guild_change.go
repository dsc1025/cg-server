package storage

import (
	"context"
	"database/sql"
	"fmt"
	"strings"

	"github.com/dsc1025/cg-server/internal/character"
)

type GuildChange struct {
	Demote                  map[character.Key]int32
	Transfer                *GuildTransfer
	Admin                   bool
	ClearTitles             bool
	ID, Server              int32
	Member                  character.Key
	Sequence, Before, After int32
	Title, Permissions      int32
	Name, Room              string
}

type GuildTransfer struct {
	Leader character.Key
	Actor  GuildMember
}

func (s *Store) ChangeGuild(ctx context.Context, c GuildChange) error {
	if c.ID < 0 || c.Server < 0 {
		return ErrConflict
	}
	return s.transaction(ctx, func(tx *sql.Tx) error {
		if c.Member.Account == "" {
			if c.ClearTitles {
				var fields [32]string
				for i := range fields {
					fields[i] = fmt.Sprintf("titleName%d='',commition%d=0", i, i)
				}
				return one(ctx, tx, "UPDATE tbl_guild SET "+strings.Join(fields[:], ",")+" WHERE guildID=? AND serverNumber=?", c.ID, c.Server)
			}
			if c.Title == -1 {
				return one(ctx, tx, "UPDATE tbl_guild SET guildName=?,roomName=? WHERE guildID=? AND serverNumber=?", c.Name, c.Room, c.ID, c.Server)
			}
			if c.Title < 0 || c.Title >= 32 {
				return ErrConflict
			}
			query := fmt.Sprintf("UPDATE tbl_guild SET titleName%d=?,commition%d=? WHERE guildID=? AND serverNumber=?", c.Title, c.Title)
			return one(ctx, tx, query, c.Name, int8(c.Permissions), c.ID, c.Server)
		}
		where := " WHERE CdKey=? AND RegistNumber=? AND guildID=? AND sequence=? AND titleID=?"
		if len(c.Demote) > 0 {
			if !c.Admin || c.Transfer != nil || c.After != 0 || c.Before < 0 || c.Sequence <= 0 {
				return ErrConflict
			}
			for key, seq := range c.Demote {
				if key == c.Member || seq <= 0 {
					return ErrConflict
				}
				if err := one(ctx, tx, "UPDATE tbl_character SET titleID=31"+where, key.Account, key.Registration, c.ID, seq, 0); err != nil {
					return err
				}
			}
			if c.Before == 0 {
				return nil
			}
		}
		if tr := c.Transfer; tr != nil {
			a := tr.Actor
			if !c.Admin || c.After != 0 || c.Before < 0 || c.Before >= 32 || a.Title < 0 || a.Title >= 32 || a.Sequence <= 0 || c.Sequence <= 0 || a.Key.Account == "" || tr.Leader.Account == "" {
				return ErrConflict
			}
			if c.Before != 0 {
				if err := one(ctx, tx, "UPDATE tbl_character SET titleID=0"+where, c.Member.Account, c.Member.Registration, c.ID, c.Sequence, c.Before); err != nil {
					return err
				}
			}
			if a.Key != c.Member && a.Title != c.Before {
				if err := one(ctx, tx, "UPDATE tbl_character SET titleID=?"+where, c.Before, a.Key.Account, a.Key.Registration, c.ID, a.Sequence, a.Title); err != nil {
					return err
				}
			}
			if tr.Leader == c.Member {
				return nil
			}
			return one(ctx, tx, "UPDATE tbl_guild SET CdKey=?,RegistNumber=? WHERE guildID=? AND serverNumber=? AND CdKey=? AND RegistNumber=?", c.Member.Account, c.Member.Registration, c.ID, c.Server, tr.Leader.Account, tr.Leader.Registration)
		}
		if c.Sequence <= 0 || c.Before < -1 || c.Before >= 32 || !c.Admin && (c.Before == 0 || c.After == 0) || c.After < -1 || c.After >= 32 || c.After == c.Before {
			return ErrConflict
		}
		switch {
		case c.Before == -1:
			return one(ctx, tx, "UPDATE tbl_character SET guildID=?,titleID=?,sequence=?,closenessMonster0=0,closenessMonster1=0,closenessMonster2=0,sortType=0 WHERE CdKey=? AND RegistNumber=? AND guildID=-1 AND EXISTS(SELECT 1 FROM tbl_guild WHERE guildID=? AND serverNumber=?)", c.ID, c.After, c.Sequence, c.Member.Account, c.Member.Registration, c.ID, c.Server)
		case c.After == -1:
			return one(ctx, tx, "UPDATE tbl_character SET guildID=-1,titleID=-1,sequence=-1,closenessMonster0=0,closenessMonster1=0,closenessMonster2=0,sortType=0"+where, c.Member.Account, c.Member.Registration, c.ID, c.Sequence, c.Before)
		default:
			return one(ctx, tx, "UPDATE tbl_character SET titleID=?"+where, c.After, c.Member.Account, c.Member.Registration, c.ID, c.Sequence, c.Before)
		}
	})
}

func (s Snapshot) WithGuildChange(c GuildChange) Snapshot {
	if _, ok := c.Demote[s.key]; ok {
		s.data.Main[321] = intCell(31)
		return s
	}
	if tr := c.Transfer; tr != nil && s.key == tr.Actor.Key && s.key != c.Member {
		s.data.Main[321] = intCell(c.Before)
		return s
	}
	if s.key != c.Member {
		return s
	}
	if c.After == -1 {
		for i, v := range [...]int32{-1, -1, -1, 0, 0, 0, 0} {
			s.data.Main[320+i] = intCell(v)
		}
	} else {
		if c.Before == -1 {
			s = s.WithGuildLeader(c.Member, c.ID, c.Sequence)
		}
		s.data.Main[321] = intCell(c.After)
	}
	return s
}
