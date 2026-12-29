namespace Login3.Contracts;

public record Credentials(string Username, string Password);
public record Session(string Username, bool IsAdmin);
public record Applicant(long Id, string Username, long Version);
public record Decision(long Version, bool Approve);
public record AuditEntry(string Actor, string Username, string Action, string Utc);
public record LoginResult(string Token, Session User);
