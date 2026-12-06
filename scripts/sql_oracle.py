"""CI-only RedBase shell results compared with SQLite, including database reopen."""
import json
import re
import sqlite3
import subprocess
from pathlib import Path

root = Path(__file__).resolve().parents[1]
src = root / "src"
results = root / "results"
results.mkdir(exist_ok=True)
db = sqlite3.connect(":memory:")
subprocess.run([str(src / "dbcreate"), "oracle_db"], cwd=src, check=True)
queries = 0

def shell(sql, label):
    run = subprocess.run([str(src / "redbase"), "oracle_db"], input=sql + "\nexit;\n", cwd=src,
                         text=True, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=60)
    (results / (label + ".log")).write_text(run.stdout)
    assert run.returncode == 0, (label, run.returncode)
    return run.stdout

def check(sql):
    global queries
    expected = sorted(db.execute(sql).fetchall())
    output = shell("queryplans on;\n" + sql + ";", "sql-query-%03d" % queries)
    rows = []
    for line in output.splitlines():
        if re.fullmatch(r"\s*-?\d+(?:\s+-?\d+)*\s*", line):
            rows.append(tuple(map(int, line.split())))
    assert sorted(rows) == expected, (sql, expected, rows, output)
    if "oracle_b" in sql:
        output = shell('queryplans on;\nset ex_hash="yes";\n' + sql + ";", "hash-query-%03d" % queries)
        hashed = [tuple(map(int, line.split())) for line in output.splitlines()
                  if re.fullmatch(r"\s*-?\d+(?:\s+-?\d+)*\s*", line)]
        assert sorted(hashed) == expected, ("EXHashJoin", sql, expected, hashed, output)
        assert "EXHashJoin" in output, ("extension not selected", output)
    queries += 1

shell("create table oracle_a(id i, k i, v i);\ncreate table oracle_b(k i, w i);", "schema")
db.executescript("create table oracle_a(id int,k int,v int);create table oracle_b(k int,w int);")
commands = []
for i in range(80):
    values = (i, i % 11, i * 3 - 100)
    sql = "insert into oracle_a values(%d,%d,%d);" % values
    commands.append(sql)
    db.execute(sql)
for i in range(310):
    sql = "insert into oracle_b values(%d,%d);" % (i % 11, 1000 + i)
    commands.append(sql)
    db.execute(sql)
shell("\n".join(commands), "insert")
for condition in ["id=17", "id<9", "id>=70", "k=3", "v<0", "id>100", "id>=4 and id<12"]:
    check("select id,k,v from oracle_a where " + condition)
shell("create index oracle_a(id);\ncreate index oracle_b(k);", "indexes")
for i in [0, 1, 17, 79, 100]:
    check("select id,k,v from oracle_a where id=%d" % i)
check("select oracle_a.id,oracle_b.w from oracle_a,oracle_b where oracle_a.k=oracle_b.k")
check("select oracle_a.id,oracle_b.w from oracle_a,oracle_b where oracle_b.k=oracle_a.k and oracle_a.id>30")
check("select oracle_a.id,oracle_b.w from oracle_a,oracle_b where oracle_a.k=oracle_b.k and oracle_a.v<oracle_b.w")
for sql in ["update oracle_a set v=777 where id=17", "delete from oracle_a where id<10",
            "update oracle_a set id=90 where id=79"]:
    shell(sql + ";", "mutation-%03d" % queries)
    db.execute(sql)
    check("select id,k,v from oracle_a")
    check("select id,k,v from oracle_a where id=17")
check("select id,k,v from oracle_a where id=90")
check("select oracle_a.id,oracle_b.w from oracle_a,oracle_b where oracle_a.k=oracle_b.k and oracle_a.id>60")
shell("drop index oracle_a(id);", "drop-index")
check("select id,k,v from oracle_a where id=17")
(results / "sql-oracle.json").write_text(json.dumps({"queries": queries, "oracle": "sqlite3", "reopen_each_query": True}, indent=2))
print("SQLite oracle comparisons passed:", queries)
