/* Copyright (C) 2020 Christoph Theis */

// Datenbase engine for TTM

# ifndef  TTDBSE_H
# define  TTDBSE_H


#include  "SQLInclude.h"
#include  "Connection.h"

#include  <list>
#include  <string>

class  CpStore;
class  LtStore;
class  NaStore;


// Wrapper fuer die Connections etc.
class  TTDbse
{
  // Tabelle der verwendeten Typen
  // Singleton-Funktionen
  public:
    static TTDbse * instance() {return selfPtr ? selfPtr : (selfPtr = new TTDbse);}

    // DB version in this intance
    static unsigned DbVersion;

 // Some helpers
    // Connection string parsen
    static bool GetWindowsAuthentication(const wxString &connStr);
    static wxString GetServer(const wxString &connStr);
    static wxString GetDatabase(const wxString &connStr);
    static wxString GetUser(const wxString &connStr);
    static wxString GetPassword(const wxString &connStr);

  private:
    static  TTDbse * selfPtr;

  public:
    // Engine ist eine Verbindung zur Datenbank
    TTDbse() {defaultConnection = NULL;}
   ~TTDbse() {delete defaultConnection;};

  public:
    // Allgemeine API fuer Datenbank:
    // Datenbank oeffnen bzw. erzeugen
    bool CreateDatabase(
        const wxString &name, const wxString &server,
        bool windowsAuthentication, const wxString &user, const wxString &pwd, 
        short &type, short &table);
    bool OpenDatabase(const wxString &connStr, bool throwError = true);
    bool DetachDatabase(const wxString &connStr, bool throwError = true);
    bool CloseDatabase();
    
    bool BackupDatabase(const wxString &fileName);
    
    bool RestoreDatabase(const wxString &fileName, const wxString &dir);

    // Defaultconnection
    Connection * GetDefaultConnection();

    // Clone der Connection
    Connection * GetNewConnection();
    
    // Connect string
    const wxString & GetConnectionString() const {return strDsn;}

    wxString GetServer() const;
    wxString GetDatabase() const;
    bool     IsWindowsAuthenticaton() const;
    wxString GetUsername() const;
    wxString GetPassword() const;
    
    // List all servers in the network
    std::list<wxString> ListServers() const;
    
    // List all databases on server. Return a std::list<wxString>
    std::list<wxString> ListDatabases(const wxString &server, const wxString &connStr = wxEmptyString) const;

    // Check if the touornament is on a local server
    bool IsLocal() const {return Connection::IsLocalAddress(GetServer());}

    // Test if tournament has schedule
    bool IsScheduled() const;

    // Test if tournament has started
    bool IsStarted() const;

    // Test if tournament has finished
    bool IsFinished() const;

    // Darf der User ein Backup der aktuellen DB machen (ohne Fehlermeldung)
    bool IsBackupAllowed() {return IsBackupAllowed(GetDatabase());}

  private:
    // Rollen fuer DB erzeugen
    bool  CreateRoles();
    // Domains fuer DB erzeugen
    bool  CreateDomains();
    // Neue Datenbank erzeugen
    bool  CreateTables();
    // Update einer Datenbank
    bool  UpdateTables(long version);

    bool EnableAllTriggers(bool enable);

    wxString GetDsnPart(const wxString &part) const;

    // Backup von einem entfernten Server, wird von BackupDatabase aufgerufen
    bool BackupRemoteDatabase(const wxString &localFile);

    // Rechte fuer Backup: BACKUP DATABASE bzw. (remote) ADMINISTER BULK OPERATIONS
    bool IsBackupAllowed(const wxString & name);
    bool IsBulkOperationAllowed();

  private:
    wxString  strDsn;
    wxString  strUser;
    wxString  strPwd;
    
    Connection * defaultConnection;
};


inline  bool TTDbse::CloseDatabase()
{
  delete defaultConnection;
  defaultConnection = 0;

  return true;
}


# endif