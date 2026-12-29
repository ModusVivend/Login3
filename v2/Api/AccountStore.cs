using Login3.Contracts;
using Microsoft.AspNetCore.Identity;
using Microsoft.Data.Sqlite;

sealed class AccountStore(string path)
{
    readonly PasswordHasher<string> hasher = new();

    SqliteConnection Open()
    {
        var db = new SqliteConnection(new SqliteConnectionStringBuilder
            { DataSource = path, ForeignKeys = true }.ToString());
        db.Open();
        return db;
    }

    public bool Initialize()
    {
        using var db = Open();
        using var cmd = db.CreateCommand();
        cmd.CommandText = """
            CREATE TABLE IF NOT EXISTS Accounts(
              Id INTEGER PRIMARY KEY, Username TEXT NOT NULL UNIQUE COLLATE NOCASE,
              PasswordHash TEXT NOT NULL, Admin INTEGER NOT NULL DEFAULT 0,
              Status TEXT NOT NULL DEFAULT 'pending' CHECK(Status IN ('pending','approved','rejected')),
              Version INTEGER NOT NULL DEFAULT 0);
            CREATE TABLE IF NOT EXISTS Reviews(
              Id INTEGER PRIMARY KEY, Actor TEXT NOT NULL, AccountId INTEGER NOT NULL REFERENCES Accounts(Id),
              Action TEXT NOT NULL, Utc TEXT NOT NULL DEFAULT CURRENT_TIMESTAMP);
            SELECT COUNT(*) FROM Accounts WHERE Admin=1;
            """;
        return (long)cmd.ExecuteScalar()! > 0;
    }

    public bool Create(Credentials input, bool bootstrap = false)
    {
        using var db = Open();
        using var cmd = db.CreateCommand();
        cmd.CommandText = """
            INSERT INTO Accounts(Username, PasswordHash, Admin, Status)
            VALUES ($user,$hash,$admin,$status) ON CONFLICT(Username) DO NOTHING
            """;
        cmd.Parameters.AddWithValue("$user", input.Username);
        cmd.Parameters.AddWithValue("$hash", hasher.HashPassword(input.Username, input.Password));
        cmd.Parameters.AddWithValue("$admin", bootstrap);
        cmd.Parameters.AddWithValue("$status", bootstrap ? "approved" : "pending");
        return cmd.ExecuteNonQuery() == 1;
    }

    public Session? Authenticate(Credentials input)
    {
        using var db = Open();
        using var cmd = db.CreateCommand();
        cmd.CommandText = "SELECT Username,PasswordHash,Admin FROM Accounts WHERE Username=$user AND Status='approved'";
        cmd.Parameters.AddWithValue("$user", input.Username);
        using var row = cmd.ExecuteReader();
        if (!row.Read() || hasher.VerifyHashedPassword(row.GetString(0), row.GetString(1), input.Password)
                == PasswordVerificationResult.Failed) return null;
        return new(row.GetString(0), row.GetBoolean(2));
    }

    public List<Applicant> Pending()
    {
        using var db = Open();
        using var cmd = db.CreateCommand();
        cmd.CommandText = "SELECT Id,Username,Version FROM Accounts WHERE Status='pending' ORDER BY Id";
        using var row = cmd.ExecuteReader();
        List<Applicant> result = [];
        while (row.Read()) result.Add(new(row.GetInt64(0), row.GetString(1), row.GetInt64(2)));
        return result;
    }

    public bool Review(string actor, long id, Decision decision)
    {
        using var db = Open();
        using var tx = db.BeginTransaction();
        using var cmd = db.CreateCommand();
        cmd.Transaction = tx;
        cmd.CommandText = """
            UPDATE Accounts SET Status=$status, Version=Version+1
            WHERE Id=$id AND Version=$version AND Status='pending' AND Admin=0
            """;
        cmd.Parameters.AddWithValue("$id", id);
        cmd.Parameters.AddWithValue("$status", decision.Approve ? "approved" : "rejected");
        cmd.Parameters.AddWithValue("$version", decision.Version);
        if (cmd.ExecuteNonQuery() != 1) return false;
        cmd.CommandText = "INSERT INTO Reviews(Actor,AccountId,Action) VALUES($actor,$id,$status)";
        cmd.Parameters.AddWithValue("$actor", actor);
        cmd.ExecuteNonQuery();
        tx.Commit();
        return true;
    }

    public List<AuditEntry> History()
    {
        using var db = Open();
        using var cmd = db.CreateCommand();
        cmd.CommandText = """
            SELECT Actor,Username,Action,Utc FROM Reviews r JOIN Accounts a ON a.Id=r.AccountId
            ORDER BY r.Id DESC LIMIT 100
            """;
        using var row = cmd.ExecuteReader();
        List<AuditEntry> result = [];
        while (row.Read()) result.Add(new(row.GetString(0), row.GetString(1), row.GetString(2), row.GetString(3)));
        return result;
    }
}
