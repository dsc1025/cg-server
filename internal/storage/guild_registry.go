package storage

import (
	"context"
	"database/sql"
	"fmt"
	"unicode/utf8"

	"github.com/dsc1025/cg-server/internal/character"
)

type GuildMember struct {
	Online                        int32
	Key                           character.Key
	Level, Image, Sequence, Title int32
	Name, OwnTitle                string
}

type GuildGuardian struct {
	Use    int32
	Active bool
	Name   string
	Fields [35]int32
	Type   int32
}

func (r GuildGuardian) UseValue() int32 {
	if r.Active && r.Use == 0 {
		return 1
	}
	return r.Use
}

type Guild struct {
	Updated int32
	GuildRequest
	ID, Mark  int32
	Brief     string
	Members   []GuildMember
	Guardians [3]GuildGuardian
}

type GuildRegistry map[int32]*Guild

func guildText(s string, n int) string {
	if len(s) <= n {
		return s
	}
	for n > 0 && !utf8.RuneStart(s[n]) {
		n--
	}
	return s[:n]
}

func (s *Store) GetGuild(ctx context.Context, id, server int32) (string, int, error) {
	var leader string
	var count int
	err := s.db.QueryRowContext(ctx, "SELECT c.Name,(SELECT COUNT(*) FROM tbl_character m WHERE m.guildID=g.guildID) FROM tbl_guild g JOIN tbl_character c ON c.CdKey=g.CdKey AND c.RegistNumber=g.RegistNumber WHERE g.guildID=? AND g.serverNumber=?", id, server).Scan(&leader, &count)
	return leader, count, err
}

func (s *Store) LoadGuilds(ctx context.Context) (GuildRegistry, error) {
	registry := GuildRegistry{}
	err := s.transaction(ctx, func(tx *sql.Tx) error {
		read := func(query string, scan func(*sql.Rows) error) error {
			rows, err := tx.QueryContext(ctx, query)
			if err != nil {
				return err
			}
			defer rows.Close()
			for rows.Next() {
				if err := scan(rows); err != nil {
					return err
				}
			}
			return rows.Err()
		}
		cols := "guildID,CdKey,RegistNumber,serverNumber,roomType,guildName,roomName,brief,createTime,lastAccess,floorID"
		for i := range 32 {
			cols += fmt.Sprintf(",titleName%d,commition%d", i, i)
		}
		if err := read("SELECT "+cols+",guildMark FROM tbl_guild", func(rows *sql.Rows) error {
			g := new(Guild)
			args := []any{&g.ID, &g.Leader.Account, &g.Leader.Registration, &g.Server, &g.RoomType, &g.Name, &g.Room, &g.Brief, &g.Created, &g.LastAccess, &g.Floor}
			for i := range g.Titles {
				args = append(args, &g.Titles[i], &g.Permissions[i])
			}
			if err := rows.Scan(append(args, &g.Mark)...); err != nil {
				return err
			}
			if g.ID < 0 || registry[g.ID] != nil {
				return ErrConflict
			}
			g.Name, g.Room, g.Brief = guildText(g.Name, 31), guildText(g.Room, 31), guildText(g.Brief, 99)
			for i := range g.Titles {
				g.Titles[i] = guildText(g.Titles[i], 31)
				g.Permissions[i] = int32(uint8(g.Permissions[i]))
			}
			registry[g.ID] = g
			return nil
		}); err != nil {
			return err
		}
		if err := read("SELECT Lv,FaceImageNumber,sequence,RegistNumber,CdKey,Name,titleID,OwnTitle,guildID FROM tbl_character WHERE guildID>=0 ORDER BY guildID,sequence", func(rows *sql.Rows) error {
			var m GuildMember
			var id int32
			if err := rows.Scan(&m.Level, &m.Image, &m.Sequence, &m.Key.Registration, &m.Key.Account, &m.Name, &m.Title, &m.OwnTitle, &id); err != nil {
				return err
			}
			if g := registry[id]; g != nil {
				if len(g.Members) >= 110 {
					return ErrConflict
				}
				m.Name, m.OwnTitle = guildText(m.Name, 31), guildText(m.OwnTitle, 31)
				g.Members = append(g.Members, m)
				if m.Key == g.Leader {
					g.Sequence = m.Sequence
				}
			}
			return nil
		}); err != nil {
			return err
		}
		cols = "guildID,roomNumber,isUse,monsterName,monsterID,metamorph,imageNumber,eggImage,totalAge,`year`,yearCount,maxIntake,hunger,escapeCnt,mostFavoriteCnt"
		for _, group := range []struct {
			name string
			size int
		}{{"elements", 4}, {"personality", 8}, {"favorite", 5}, {"mostFavoriteNum", 0}, {"mostFavorite", 5}} {
			if group.size == 0 {
				cols += "," + group.name
				continue
			}
			for i := 1; i <= group.size; i++ {
				cols += fmt.Sprintf(",%s%d", group.name, i)
			}
		}
		return read("SELECT "+cols+",poolGold,roomID FROM tbl_guildmonster", func(rows *sql.Rows) error {
			var id, room, active int32
			var r GuildGuardian
			args := []any{&id, &room, &active, &r.Name}
			for i := range r.Fields {
				args = append(args, &r.Fields[i])
			}
			if err := rows.Scan(append(args, &r.Type)...); err != nil {
				return err
			}
			if g := registry[id]; g != nil {
				if room < 0 || room >= 3 {
					return ErrConflict
				}
				if active == 0 {
					r = GuildGuardian{}
				} else {
					r.Active = true
					r.Use = active
					r.Name = guildText(r.Name, 24)
				}
				g.Guardians[room] = r
			}
			return nil
		})
	})
	if err != nil {
		return nil, err
	}
	return registry, nil
}

func (s Snapshot) WithGuildLeader(key character.Key, id, sequence int32) Snapshot {
	if s.key != key || id < 0 || sequence < 0 {
		return s
	}
	for i, v := range [...]int32{id, 0, sequence, 0, 0, 0, 0} {
		s.data.Main[320+i] = intCell(v)
	}
	return s
}
