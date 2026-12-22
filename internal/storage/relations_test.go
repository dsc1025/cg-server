package storage

import (
	"context"
	"database/sql/driver"
	"errors"
	"github.com/dsc1025/cg-server/internal/character"
	"io"
	"reflect"
	"strconv"
	"strings"
	"testing"
)

type script struct {
	guildRows  []Rows
	noChange   int
	missUnlock bool
	selection  map[string]Rows
	flags      Rows
	users      Rows
	ipCount    int
	quota      Rows
	exists     bool
	calls      []string
	fail       int
	data       Bundle
	owned      bool
	writes     [][]driver.NamedValue
}

func (s *script) step(q string) error {
	s.calls = append(s.calls, q)
	if len(s.calls) == s.fail {
		return errors.New("injected")
	}
	return nil
}
func (c *testConn) ExecContext(_ context.Context, q string, args []driver.NamedValue) (driver.Result, error) {
	s := c.p.script
	if strings.Count(q, "?") != len(args) {
		return nil, ErrConflict
	}
	if e := s.step(q); e != nil {
		return nil, e
	}
	s.writes = append(s.writes, args)
	if s.noChange == len(s.calls) || s.missUnlock && strings.HasPrefix(q, "DELETE FROM tbl_lock WHERE ") {
		return driver.RowsAffected(0), nil
	}
	return driver.RowsAffected(1), nil
}

type resultRows struct {
	cols []string
	rows Rows
}

func (r *resultRows) Columns() []string { return r.cols }
func (r *resultRows) Close() error      { return nil }
func (r *resultRows) Next(dst []driver.Value) error {
	if len(r.rows) == 0 {
		return io.EOF
	}
	for i, x := range bindings(r.rows[0]) {
		dst[i] = x
	}
	r.rows = r.rows[1:]
	return nil
}
func (c *testConn) QueryContext(_ context.Context, q string, args []driver.NamedValue) (driver.Rows, error) {
	s := c.p.script
	if e := s.step(q); e != nil {
		return nil, e
	}
	if len(s.guildRows) > 0 {
		rows := s.guildRows[0]
		s.guildRows = s.guildRows[1:]
		width := 1
		if len(rows) > 0 {
			width = len(rows[0])
		}
		return &resultRows{make([]string, width), rows}, nil
	}
	if rows, ok := s.selection[q]; ok {
		width := 1
		if q == shortcutSQL {
			width = 2
		} else if q == byCDKey {
			width = 16
		} else if q == byAccount {
			width = 9
		}
		if q == listSQL {
			width = 20
		}
		return &resultRows{make([]string, width), rows}, nil
	}
	if strings.Contains(q, "FROM tbl_lock2 WHERE IP=") {
		return &resultRows{[]string{"count"}, Rows{{value(s.ipCount)}}}, nil
	}
	if strings.HasPrefix(q, "SELECT CdKey,AccountID,AccountPassWord,") {
		return &resultRows{strings.Split("CdKey,AccountID,AccountPassWord,EnableFlg,UseFlg,BadMsg", ","), s.users}, nil
	}
	if strings.HasPrefix(q, "SELECT TrialFlg,DownFlg FROM tbl_user") {
		return &resultRows{[]string{"TrialFlg", "DownFlg"}, s.flags}, nil
	}
	if strings.HasPrefix(q, quotaQuery) {
		return &resultRows{[]string{"last_success", "daily_count"}, s.quota}, nil
	}
	if q == accountQuery {
		var rows Rows
		if s.exists {
			rows = Rows{{value(1)}}
		}
		return &resultRows{[]string{"1"}, rows}, nil
	}
	if strings.HasSuffix(q, " LIMIT 0") {
		return &resultRows{cols: []string{"1"}}, nil
	}
	if strings.Contains(q, "FROM tbl_lock ") {
		r := &resultRows{cols: []string{"1"}}
		if s.owned {
			r.rows = Rows{{{"1", true}}}
		}
		return r, nil
	}
	if strings.Contains(q, "FROM tbl_character ") {
		return &resultRows{strings.Split(mainColumns, ","), Rows{s.data.Main[:]}}, nil
	}
	for _, r := range s.data.relations() {
		if strings.Contains(q, "FROM "+r.table+" ") {
			return &resultRows{strings.Split(r.columns, ","), *r.rows}, nil
		}
	}
	return nil, ErrConflict
}
func value(n int) Cell { return Cell{strconv.Itoa(n), true} }
func fixture() (character.Key, Limits, Bundle) {
	var b Bundle
	b.Main[49] = value(1)
	b.Main[265] = Cell{"a", true}
	for _, r := range b.relations() {
		add := func(pool, place int) {
			row := make([]Cell, r.width)
			row[r.account] = b.Main[265]
			row[r.account+1] = value(1)
			row[r.place] = value(place)
			if r.pool >= 0 {
				row[r.pool] = value(pool)
			}
			*r.rows = append(*r.rows, row)
		}
		add(0, 1)
		if r.pool >= 0 {
			add(1, 2)
		}
		if r.width == 96 {
			add(20, 2014)
			add(25, 2520)
		}
	}
	b.Items[0][77] = Cell{"测试'\\", true}
	b.Pets[0][46] = value(25)
	return character.Key{Account: "a", Registration: 1}, Limits{10, 28, 20, 5}, b
}
func TestRelations(t *testing.T) {
	k, l, b := fixture()
	p := &probe{script: &script{data: b}}
	s, e := openPool(t.Context(), p)
	if e != nil {
		t.Fatal(e)
	}
	defer s.Close()
	loaded, e := s.LoadBundle(t.Context(), k, l)
	if e != nil || !reflect.DeepEqual(loaded, b) {
		t.Fatal(e)
	}
	if EatRemaining(EatDeadline(25, 100), 110) != 15 || EatRemaining(125, 130) != 0 {
		t.Fatal("cooldown")
	}
	for _, bad := range []func(*Bundle){
		func(x *Bundle) { x.Items = append(x.Items, x.Items[1]) },
		func(x *Bundle) { x.Pets = x.Pets[:1] },
		func(x *Bundle) { x.Items[2][93] = value(2015) },
		func(x *Bundle) { x.Contacts[0][2] = value(60) },
		func(x *Bundle) { x.Skills[0] = nil },
		func(x *Bundle) { x.Pets[0][104] = Cell{strings.Repeat("a", 201), true} },
	} {
		x := b.clone()
		bad(&x)
		if x.Validate(k, l) == nil {
			t.Fatal("accepted invalid relation")
		}
	}
	for i := 1; i <= 5; i++ {
		p.script = &script{data: b, fail: i}
		got, err := s.LoadBundle(t.Context(), k, l)
		if err == nil || !reflect.DeepEqual(got, Bundle{}) || len(p.script.writes) != 0 || p.rollbacks != i {
			t.Fatal(i)
		}
	}
}

func TestReadiness(t *testing.T) {
	for i := 0; i <= 9; i++ {
		p := &probe{script: &script{fail: i}}
		s, e := openPool(t.Context(), p)
		if e != nil {
			t.Fatal(e)
		}
		e = s.CheckSchema(t.Context())
		s.Close()
		if (e == nil) != (i == 0) || len(p.script.writes) != 0 || i == 0 && len(p.script.calls) != 9 {
			t.Fatal(i, e)
		}
	}
}
