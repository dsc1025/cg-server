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
	if Detect([]byte("#\xff\n中文")) != UTF8 || Detect([]byte("\xa4\xa4")) != CP950 || Detect([]byte("\x81\x40")) != CP936 {
		t.Fatal("probe order")
	}
	t.Chdir(t.TempDir())
	s := strings.Repeat("x", 70000) + ",,\r\n"
	if e := os.WriteFile("资源", []byte("#\xff\n"+s), 0600); e != nil {
		t.Fatal(e)
	}
	v, e := ReadText("资源", Auto)
	if e != nil || string(v) != "\n"+s {
		t.Fatal(len(v), e)
	}
}
