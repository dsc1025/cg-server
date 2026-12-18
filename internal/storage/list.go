package storage

import (
	"context"
	"database/sql"
	"github.com/dsc1025/cg-server/internal/character"
	"strconv"
	"strings"
	"unicode/utf8"
)

type ListColumns [20]Cell

func (r CharacterRow) ListColumns() ListColumns {
	var out ListColumns
	for i, k := range [...]int{263, 49, 48, 53, 8, 11, 12, 13, 14, 15, 18, 19, 20, 21, 67, 50, 82, 2, 321, 320} {
		out[i] = r[k]
	}
	return out
}
func (c ListColumns) Record(job func(int32) (string, bool), guild func(int32) bool) (string, error) {
	var n [20]int
	for i := 1; i < len(c); i++ {
		if c[i].Valid {
			v, err := number(c[i])
			if err != nil {
				return "", err
			}
			n[i] = v
		}
	}
	if !c[16].Valid {
		n[16] = -1
	}
	if !c[18].Valid || !c[19].Valid || n[19] == -1 || guild == nil || !guild(int32(n[19])) {
		n[18] = -1
	}
	title := "?"
	if job != nil {
		if name, ok := job(int32(n[15])); ok {
			title = name
		}
	}
	if len(title) > 62 {
		end := 62
		for end > 0 && !utf8.RuneStart(title[end]) {
			end--
		}
		title = title[:end]
	}
	name := c[0].Text
	var fields []string
	for i := 2; i <= 14; i++ {
		v := n[i]
		if i >= 5 && i <= 9 {
			v /= 100
		}
		fields = append(fields, strconv.Itoa(v))
	}
	fields = append(fields, name, strconv.Itoa(n[1]), title, strconv.Itoa(n[16]), strconv.Itoa(n[17]), strconv.Itoa(n[18]))
	text := name + "|" + strings.Join(fields, "\\z") + "|"
	if len(text) >= 1024 {
		return "", ErrConflict
	}
	return text, nil
}

type CharacterList struct {
	Server  string
	Locked  bool
	Trial   int32
	Entries []ListColumns
}

const listSQL = "SELECT Name,RegistNumber,DataPlaceNumber,FaceImageNumber,Lv,Vital,Str,Tough,Quick,Magic,Attrib_Earth,Attrib_Water,Attrib_Fire,Attrib_Wind,LoginCount,MainJob,RenewalFlg,BaseBaseImageNumber,titleID,guildID FROM tbl_character WHERE CdKey=?"

func (s *Store) ListCharacters(ctx context.Context, account character.AccountID, ip string, limit int32) (CharacterList, error) {
	var out CharacterList
	if account == "" {
		return out, ErrConflict
	}
	if limit != 0 {
		var count int32
		if err := s.db.QueryRowContext(ctx, "SELECT COUNT(*) FROM tbl_lock2 WHERE IP=?", ip).Scan(&count); err != nil {
			return out, err
		}
		if count >= limit {
			return CharacterList{Locked: true}, nil
		}
	}
	var server sql.NullString
	err := s.db.QueryRowContext(ctx, serverLockSQL, account).Scan(&server)
	if err == nil {
		return CharacterList{Locked: true, Server: server.String}, nil
	}
	if err != sql.ErrNoRows {
		return out, err
	}
	var trial, down sql.NullInt32
	if err = s.db.QueryRowContext(ctx, "SELECT TrialFlg,DownFlg FROM tbl_user WHERE CdKey=?", account).Scan(&trial, &down); err != nil {
		return out, err
	}
	out.Trial = trial.Int32
	rows, err := s.db.QueryContext(ctx, listSQL, account)
	if err != nil {
		return CharacterList{}, err
	}
	defer rows.Close()
	for rows.Next() {
		var c ListColumns
		if err = scanCells(rows, c[:]); err != nil {
			return CharacterList{}, err
		}
		out.Entries = append(out.Entries, c)
	}
	if err = rows.Err(); err != nil {
		return CharacterList{}, err
	}
	return out, nil
}
