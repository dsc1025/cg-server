package resource

import (
	"os"
	"strings"
	"testing"
)

func TestPrivateRange(t *testing.T) {
	v, e := Decode([]byte("A\xc6\xa1\xc7\x40\xc8\xfe\xa4\xa4"), CP950)
	if e != nil || string(v) != "A\uf6b1\uf70f\uf848中" {
		t.Fatal(string(v), e)
	}
}

func TestText(t *testing.T) {
	for _, x := range []struct {
		raw, want string
		cs        Charset
	}{{"繁简", "繁简", UTF8}, {"\xa4\xa4", "中", CP950}, {"\xbc\xf2", "简", CP936}, {"", "", UTF8}} {
		if v, e := Field([]byte(x.raw), x.cs, len(x.want)+1); e != nil || v != x.want {
			t.Fatal(v, e)
		}
		if _, e := Field([]byte(x.raw), x.cs, len(x.want)); e == nil {
			t.Fatal("missing terminator")
		}
	}
	for _, cs := range []Charset{UTF8, CP936, CP950} {
		if _, e := Decode([]byte{0xa4}, cs); e == nil {
			t.Fatal("invalid tail")
		}
	}
	t.Chdir(t.TempDir())
	if e := os.WriteFile("资源", []byte("正常\n\xbc\xf2"), 0600); e != nil {
		t.Fatal(e)
	}
	if _, e := ReadText("资源"); e == nil || !strings.Contains(e.Error(), ":2:") {
		t.Fatal("missing UTF-8 error on line 2", e)
	}
	s := strings.Repeat("中", 24000) + ",,\r\n"
	if e := os.WriteFile("资源", []byte("\ufeff"+s), 0600); e != nil {
		t.Fatal(e)
	}
	v, e := ReadText("资源")
	if e != nil || string(v) != s {
		t.Fatal(len(v), e)
	}
	count := 0
	lines(string(v), func(line string) {
		count++
		if line != strings.TrimSuffix(s, "\r\n") {
			t.Fatal("split UTF-8 record")
		}
	})
	if count != 1 || clip("甲乙", 5) != "甲" || clip("甲😀", 6) != "甲" {
		t.Fatal("UTF-8 boundary")
	}
}
