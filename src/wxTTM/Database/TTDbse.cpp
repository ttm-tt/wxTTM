/* Copyright (C) 2020 Christoph Theis */

// Datenbankengine

#include  "stdafx.h"

#include  <windows.h>
#include  <sddl.h>

#include   <io.h>
#include   <sys/stat.h>
#include   <direct.h>

#include   <list>
#include   <string>

# include  "TT32App.h"
# include  "TTDbse.h"
# include  "DriverManager.h"
# include  "Connection.h"
# include  "Statement.h"
# include  "SQLException.h"

#include  <wx/wfstream.h>

#include  "IdStore.h"
#include  "CpStore.h"
#include  "NaStore.h"
#include  "PsStore.h"
#include  "PlStore.h"
#include  "SyStore.h"
#include  "MdStore.h"
#include  "MpStore.h"
#include  "LtStore.h"
#include  "NmStore.h"
#include  "NtStore.h"
#include  "TmStore.h"
#include  "RkStore.h"
#include  "GrStore.h"
#include  "StStore.h"
#include  "MtStore.h"
#include  "XxStore.h"
#include  "UpStore.h"
#include  "RpStore.h"
#include  "PoStore.h"

#include  "CpListStore.h"
#include  "NaListStore.h"
#include  "PlListStore.h"
#include  "LtListStore.h"
#include  "NtListStore.h"
#include  "TmListStore.h"
#include  "SyListStore.h"
#include  "MdListStore.h"
#include  "MpListStore.h"
#include  "GrListStore.h"
#include  "StListStore.h"
#include  "RkListStore.h"
#include  "MtListStore.h"
#include  "XxListStore.h"
#include  "UpListStore.h"
#include  "RpListStore.h"

#include  "LtEntryStore.h"
#include  "NtEntryStore.h"
#include  "TmEntryStore.h"
#include  "StEntryStore.h"
#include  "TbEntryStore.h"
#include  "RkEntryStore.h"
#include  "MtEntryStore.h"
#include  "NmEntryStore.h"

#include  "ReportStore.h"

#include  "InfoSystem.h"
#include  "Profile.h"

#include  "Res.h"

#define  DB_VERSION  187

unsigned TTDbse::DbVersion = DB_VERSION;

TTDbse * TTDbse::selfPtr = 0;


bool  TTDbse::GetWindowsAuthentication(const wxString &connStr)
{
  static wxRegEx authRegEx("Trusted_Connection=([^;]+);");
  return authRegEx.Matches(connStr) && authRegEx.GetMatch(connStr, 1) == "Yes";
}


wxString  TTDbse::GetServer(const wxString &connStr)
{
  static wxRegEx serverRegEx("SERVER=([^;]+);");
  return serverRegEx.Matches(connStr) ? serverRegEx.GetMatch(connStr, 1) : wxString();
}


wxString  TTDbse::GetDatabase(const wxString &connStr)
{
  static wxRegEx databaseRegEx("DATABASE=([^;]+);");
  return databaseRegEx.Matches(connStr) ? databaseRegEx.GetMatch(connStr, 1) : wxString();
}


wxString  TTDbse::GetUser(const wxString &connStr)
{
  static wxRegEx userRegEx("UID=([^;]+);");
  return userRegEx.Matches(connStr) ? userRegEx.GetMatch(connStr, 1) : wxString();
}


wxString  TTDbse::GetPassword(const wxString &connStr)
{
  static wxRegEx passwordRegEx("PWD=([^;]+);");
  return passwordRegEx.Matches(connStr) ? passwordRegEx.GetMatch(connStr, 1) : wxString();
}

// -----------------------------------------------------------------------

bool  TTDbse::CreateDatabase(const wxString &database, const wxString &server, 
                             bool windowsAuthentication, const wxString &user, const wxString &pwd, 
                             short &type, short &table)
{
  // Try to open database the usual way
  wxString  connStr = 
      windowsAuthentication ?
          wxString::Format("DATABASE=%s;DRIVER=SQL Server;SERVER=%s;Trusted_Connection=Yes;AnsiNPW=No;",
          database.wx_str(), server.wx_str()) :
      wxString::Format("DATABASE=%s;DRIVER=SQL Server;SERVER=%s;Trusted_Connection=No;UID=%s;PWD=%s;AnsiNPW=No;",
          database.wx_str(), server.wx_str(), user.wx_str(), pwd.wx_str())
  ;

  if ( OpenDatabase(connStr, Connection::IsLocalAddress(server) ? false : true) )
  {
    type  = IdStore::GetType();
    table = IdStore::GetTable();
    return true;
  }
    
  // Entfernte DB muessen existieren
  if ( !Connection::IsLocalAddress(server) )
    return false;
    
  bool exists = false;
  
  // Login to master DB and execute CREATE DATABASE statement
  try
  {
    wxString  masterStr = 
        "DATABASE=master;DRIVER=SQL Server;SERVER=" + server + ";";
    
    if (windowsAuthentication)
      masterStr += "Trusted_Connection=Yes;";
    else
      masterStr += "Trusted_Connection=No;UID=" + user + ";PWD=" + pwd + ";";

    Connection *masterConnection = 
        DriverManager::instance()->GetConnection(masterStr, user, pwd);
        
    // Ohne Masterconnection geht nichts
    if (!masterConnection)
      return false;         

    char *tmp = _getcwd(NULL, _MAX_PATH); 
    wxString cwd(tmp);
    wxString dir = cwd + "\\" + database + "\\";

    // Workaround for wine
    wxString serverPath = ttProfile.GetString(PRF_GLOBAL_SETTINGS, PRF_SETTINGS_DATABASEPATH);
    if (!serverPath.IsEmpty())
      serverPath += "/" + database + "/";
    else
      serverPath = dir;

    free(tmp);

    wxString  str;

    // Check if data-file and eventually log-file exist
    if ( wxAccess((dir + "tt32_dat.mdf"), 00) != -1 )
    {
      if ( wxAccess((dir + "tt32_log.ldf"), 00) != -1 )
        str = "sp_attach_db '" + database + "', '" + dir + "tt32_dat.mdf', '" + dir + "tt32_log.ldf'";
      else
        str = "sp_attach_single_file_db '"+ dir + "', '" + dir + "tt32_dat.mdf'";
        
      exists = true;
    }
    else
    {
      // Create directory
      wxMkDir(dir);
      
      str = 
          "CREATE DATABASE " + database +
          " ON (NAME = tt32_dat, FILENAME = '" + serverPath + "tt32_dat.mdf')"
          " LOG ON (NAME = tt32_log, FILENAME = '" + serverPath + "tt32_log.ldf')";
    }

    try
    {
      Statement *stmtPtr = masterConnection->CreateStatement();
      stmtPtr->ExecuteUpdate(str);

      // Change database to snapshot transactions
      str = "ALTER DATABASE " + database + " SET ALLOW_SNAPSHOT_ISOLATION ON";
      stmtPtr->ExecuteUpdate(str);

      str = "ALTER DATABASE " + database + " SET READ_COMMITTED_SNAPSHOT ON";
      stmtPtr->ExecuteUpdate(str);

      delete stmtPtr;

      delete masterConnection;
    }
    catch (SQLException &e)
    {
      infoSystem.Exception(str, e);
      return false;
    }
  }
  catch (SQLException &e)
  {
    infoSystem.Exception(wxString("Create database: ") + database, e);
    return false;
  }

  if ( !OpenDatabase(connStr) )
    return false;
    
  if (exists)
  {
    type = IdStore::GetType();
    table = IdStore::GetTable();
  }
  
  return true;
}


bool  TTDbse::OpenDatabase(const wxString &connStr, bool throwError)
{
  try
  {
    defaultConnection = DriverManager::instance()->GetConnection(connStr);
    if (!defaultConnection)
      return false;

    // Nicht per default auf AUTO_COMMIT auf false setzen, 
    // weil sonst jedes SELECT eine Transaktion startet.
    // defaultConnection->SetAutoCommit(false);
  }
  catch (SQLException &e)
  {
    if (throwError)
      infoSystem.Exception(wxString("Open database ") + connStr, e);
    return false;
  }

  if (!defaultConnection)
    return false;

  strDsn  = defaultConnection->GetConnectionString();

  // Update DB-Tables, but only for local servers
  if (!IsLocal())
    return true;

  long version = IdStore::IdVersion();

  if ((version > 0) && (version < DB_VERSION) && 
      !infoSystem.Question(_("Do you want to update database from version %d to version %d?"), version, DB_VERSION))
    return true;

  if (!UpdateTables(version))
    return true;   // XXX What to do?
    
  return true;
}


// Detach database 
bool  TTDbse::DetachDatabase(const wxString &connStr, bool throwError)
{
  wxString dbse, server, uid, pwd;
  bool auth;
  char *copy = (char *) _alloca(connStr.size() + 1);
  wxStrcpy(copy, connStr.data());
  
  dbse =   TTDbse::GetDatabase(connStr);
  server = TTDbse::GetServer(connStr);
  uid =    TTDbse::GetUser(connStr);
  pwd =    TTDbse::GetPassword(connStr);
  auth =   TTDbse::GetWindowsAuthentication(connStr);

  // Keine lokale Datenbank, also auch kein wirkliches Detach machen
  // "Loeschen" ist aber erfolgreich, das Turnier wird aus dem Ini-File geworfen
  if ( !Connection::IsLocalAddress(server) )
    return true;
  
  // Kein DB konnte ermittelt werden? Also kann sie auch nicht geloescht werden
  if (!dbse)
    return false;
    
  // Login to master DB and execute CREATE DATABASE statement
  try
  {
    wxString  masterStr = 
        "DATABASE=master;DRIVER=SQL Server;SERVER=" + wxString(server) + ";";
    
    if (auth)
      masterStr += "Trusted_Connection=Yes;";
    else
      masterStr += "Trusted_Connection=No;UID=" + uid + ";PWD=" + pwd + ";";

    Connection *masterConnection = 
        DriverManager::instance()->GetConnection(masterStr);

    if (masterConnection)
    {
      wxString  str = "sp_detach_db '";
      str += dbse;
      str += "', 'true'";

      Statement *stmtPtr = masterConnection->CreateStatement();
      stmtPtr->ExecuteUpdate(str);
      delete stmtPtr;
    }

    delete masterConnection;
  }
  catch (SQLException &e)
  {
    if (throwError)
      infoSystem.Exception(wxString("Detach dabase: ") + dbse, e);
    return false;
  }
  
  return true;
}


// -----------------------------------------------------------------------
// Create DB Roles
bool  TTDbse::CreateRoles()
{
  // return true;
  
  wxString str;
  Statement *stmtPtr = defaultConnection->CreateStatement();
  
  wxString users;
  wxString powerusers;
  wxString admins;
  
  DWORD cbName = MAX_PATH-1, cbDomainName = MAX_PATH-1;
  TCHAR builtinUsers[MAX_PATH], builtinPowerUsers[MAX_PATH], builtinAdmins[MAX_PATH], domainName[MAX_PATH];
  SID_NAME_USE peUse;
  
  PSID sid = NULL;
  
  // S-1-5-32-544: BUILTIN\Admins
  if (ConvertStringSidToSid(_T("S-1-5-32-544"), &sid) &&
      LookupAccountSid(NULL, sid, builtinAdmins, &cbName, domainName, &cbDomainName, &peUse))
  {
    admins = wxString(domainName) + "\\" + builtinAdmins;
    LocalFree(sid);
  }
  
  sid = NULL;
  cbName = cbDomainName = MAX_PATH - 1;  
  
  // S-1-5-32-547: BUILTIN\Power Users
  if (ConvertStringSidToSid(_T("S-1-5-32-547"), &sid) &&
      LookupAccountSid(NULL, sid, builtinPowerUsers, &cbName, domainName, &cbDomainName, &peUse))
  {
    powerusers = wxString(domainName) + "\\" + builtinPowerUsers;
    LocalFree(sid);
  }
    
  sid = NULL;
  cbName = cbDomainName = MAX_PATH - 1;  
  
  // S-1-5-32-545: BUILTIN\Users
  if (ConvertStringSidToSid(_T("S-1-5-32-545"), &sid) &&
      LookupAccountSid(NULL, sid, builtinUsers, &cbName, domainName, &cbDomainName, &peUse))
  {
    users = wxString(domainName) + "\\" + builtinUsers;
    LocalFree(sid);
  }
    
  try
  {
    // Default SQL Rollen
    try
    {
      stmtPtr->ExecuteUpdate(str = "CREATE ROLE ttm_results AUTHORIZATION db_datareader");
    }
    catch (SQLException&)
    {
      // Ignore error
    }

    stmtPtr->ExecuteUpdate(str = "GRANT EXECUTE ON mtSetResultProc TO ttm_results");
    stmtPtr->ExecuteUpdate(str = "GRANT EXECUTE ON mtUpdateRasterProc TO ttm_results");
    stmtPtr->ExecuteUpdate(str = "GRANT UPDATE ON MtRec (mtDateTime, mtTable, mtUmpire, mtUmpire2, mtReverse, mtBestOf) TO ttm_results");    
    stmtPtr->ExecuteUpdate(str = "GRANT UPDATE ON MtRec (mtPrintTossTime, mtPrintScoreTime, mtStartMatchTime, mtEndMatchTime, mtCheckMatchTime) TO ttm_results");
    stmtPtr->ExecuteUpdate(str = "GRANT UPDATE ON MtRec (mtWalkOverA, mtWalkOverX, mtInjuredA, mtInjuredX, mtDisqualifiedA, mtDisqualifiedX) TO ttm_results");
    stmtPtr->ExecuteUpdate(str = "GRANT UPDATE On StRec (stNoCons) TO ttm_results");
    stmtPtr->ExecuteUpdate(str = "GRANT UPDATE ON IdRec (idLast) TO ttm_results");
    stmtPtr->ExecuteUpdate(str = "GRANT UPDATE ON GrRec (grPrinted) TO ttm_results");
    stmtPtr->ExecuteUpdate(str = "GRANT INSERT, DELETE ON NmSingle TO ttm_results");
    stmtPtr->ExecuteUpdate(str = "GRANT INSERT, DELETE ON NmDouble TO ttm_results");
    stmtPtr->ExecuteUpdate(str = "GRANT INSERT, DELETE ON NmRec TO ttm_results");
  }
  catch (SQLException &e)
  {
    infoSystem.Exception(str, e);
  }

  try 
  {
    if (users.size() > 0)
    {
      stmtPtr->ExecuteUpdate(str = "CREATE USER [" + users + "] FOR LOGIN [" + users + "]");
      stmtPtr->ExecuteUpdate(str = "sp_addrolemember 'db_datareader', '" + users + "'");
      stmtPtr->ExecuteUpdate(str = "sp_addrolemember 'db_backupoperator', '" + users + "'");
      stmtPtr->ExecuteUpdate(str = "sp_addrolemember 'ttm_results', '" + users + "'");
    }
    
    if (powerusers.size() > 0)
    {
      stmtPtr->ExecuteUpdate(str = "CREATE USER [" + powerusers + "] FOR LOGIN [" + powerusers + "]");
      stmtPtr->ExecuteUpdate(str = "sp_addrolemember 'db_datareader', '" + powerusers + "'");
      stmtPtr->ExecuteUpdate(str = "sp_addrolemember 'db_datawriter', '" + powerusers + "'");
      stmtPtr->ExecuteUpdate(str = "sp_addrolemember 'db_backupoperator', '" + powerusers + "'");
    }
    
    if (admins.size() > 0)
    {
      stmtPtr->ExecuteUpdate(str = "CREATE USER [" + admins + "] FOR LOGIN [" + admins + "]");
      stmtPtr->ExecuteUpdate(str = "sp_addrolemember 'db_owner', '" + admins + "'");
    }
  }
  catch (SQLException &)
  {
    // Koennen fehlschlagen, wenn es keine entsprechenden User gibt (z.B. Wine)
    // infoSystem.Exception(str, e);
  }
  
  delete stmtPtr;
  
  return true;
}

// Create DB-Domains (entsprechend ACCESS)
bool  TTDbse::CreateDomains()
{
  return true;
}


// Create DB-Tables
bool  TTDbse::CreateTables()
{
  // Create Domains
  CreateDomains();

  // Create Tables
  IdStore::CreateTable(DB_VERSION);
  CpStore::CreateTable();
  NaStore::CreateTable();
  PsStore::CreateTable();
  PlStore::CreateTable();
  SyStore::CreateTable();
  MpStore::CreateTable();
  MdStore::CreateTable();
  LtStore::CreateTable();
  NtStore::CreateTable();
  TmStore::CreateTable();
  RkStore::CreateTable();
  GrStore::CreateTable();
  StStore::CreateTable();
  MtStore::CreateTable();
  NmStore::CreateTable();
  XxStore::CreateTable();
  UpStore::CreateTable();
  RpStore::CreateTable();
  PoStore::CreateTable();

  // Create Constraints
  MpStore::CreateConstraints();
  MdStore::CreateConstraints();
  SyStore::CreateConstraints();
  PlStore::CreateConstraints();
  LtStore::CreateConstraints();
  NtStore::CreateConstraints();
  TmStore::CreateConstraints();
  RkStore::CreateConstraints();
  CpStore::CreateConstraints();
  GrStore::CreateConstraints();
  StStore::CreateConstraints();
  MtStore::CreateConstraints();
  NmStore::CreateConstraints();
  UpStore::CreateConstraints();
  RpStore::CreateConstraints();

  // Create Views
  CpListStore::CreateView();
  NaListStore::CreateView();
  PlListStore::CreateView();
  LtListStore::CreateView();
  NtListStore::CreateView();
  TmListStore::CreateView();
  SyListStore::CreateView();
  MpListStore::CreateView();
  MdListStore::CreateView();
  GrListStore::CreateView();
  StListStore::CreateView();
  RkListStore::CreateView();
  MtListStore::CreateView();
  XxListStore::CreateView();
  UpListStore::CreateView();
  RpListStore::CreateView();

  LtEntryStore::CreateView();
  NmEntryStore::CreateView();
  NtEntryStore::CreateView();
  TmEntryStore::CreateView();
  StEntryStore::CreateView();
  TbEntryStore::CreateView();
  RkEntryStore::CreateView();
  MtEntryStore::CreateView();
  
  ReportStore::CreateView();

  // Create Roles
  CreateRoles();
  
  return true;
}


// Update DB-Tables
bool  TTDbse::UpdateTables(long version)
{
  bool res = true;
  
  defaultConnection->StartTransaction();

  if (version == 0)
    res = CreateTables();
  else if (version < DB_VERSION)
  {
    // Disable all triggers
    EnableAllTriggers(false);

    // Drop views before update
    res &= ReportStore::RemoveView();

    res &= MtEntryStore::RemoveView();
    res &= RkEntryStore::RemoveView();
    res &= TbEntryStore::RemoveView();
    res &= StEntryStore::RemoveView();
    res &= TmEntryStore::RemoveView();
    res &= NtEntryStore::RemoveView();
    res &= NmEntryStore::RemoveView();
    res &= LtEntryStore::RemoveView();

    res &= RpListStore::RemoveView();
    res &= UpListStore::RemoveView();
    res &= XxListStore::RemoveView();
    res &= MtListStore::RemoveView();
    res &= RkListStore::RemoveView();
    res &= StListStore::RemoveView();
    res &= GrListStore::RemoveView();
    res &= MpListStore::RemoveView();
    res &= MdListStore::RemoveView();
    res &= SyListStore::RemoveView();
    res &= TmListStore::RemoveView();
    res &= NtListStore::RemoveView();
    res &= LtListStore::RemoveView();
    res &= PlListStore::RemoveView();
    res &= NaListStore::RemoveView();
    res &= CpListStore::RemoveView();

    if (res)
      defaultConnection->Commit();
    else
      defaultConnection->Rollback();

    defaultConnection->StartTransaction();

    // Update Tables
    res &= IdStore::UpdateTable(version, DB_VERSION);
    res &= CpStore::UpdateTable(version);
    res &= NaStore::UpdateTable(version);
    res &= PsStore::UpdateTable(version);
    res &= PlStore::UpdateTable(version);
    res &= SyStore::UpdateTable(version);
    res &= MdStore::UpdateTable(version);
    res &= MpStore::UpdateTable(version);
    res &= LtStore::UpdateTable(version);
    res &= NtStore::UpdateTable(version);
    res &= TmStore::UpdateTable(version);
    res &= RkStore::UpdateTable(version);
    res &= GrStore::UpdateTable(version);
    res &= StStore::UpdateTable(version);
    res &= MtStore::UpdateTable(version);
    res &= NmStore::UpdateTable(version);
    res &= XxStore::UpdateTable(version);
    res &= UpStore::UpdateTable(version);
    res &= RpStore::UpdateTable(version);
    res &= PoStore::UpdateTable(version);

    // We need a commit to do all schema changes before we can continue
    // to update constraints
    if (res)
      defaultConnection->Commit();
    else
      defaultConnection->Rollback();

    // Update Constraints
    res &= MdStore::UpdateConstraints(version);
    res &= SyStore::UpdateConstraints(version);
    res &= PlStore::UpdateConstraints(version);
    res &= LtStore::UpdateConstraints(version);
    res &= NtStore::UpdateConstraints(version);
    res &= TmStore::UpdateConstraints(version);
    res &= RkStore::UpdateConstraints(version);
    res &= CpStore::UpdateConstraints(version);
    res &= GrStore::UpdateConstraints(version);
    res &= StStore::UpdateConstraints(version);
    res &= MtStore::UpdateConstraints(version);
    res &= NmStore::UpdateConstraints(version);
    res &= UpStore::UpdateConstraints(version);
    res &= RpStore::UpdateConstraints(version);

    // Update Views
    res &= CpListStore::CreateView();
    res &= NaListStore::CreateView();
    res &= PlListStore::CreateView();
    res &= LtListStore::CreateView();
    res &= NtListStore::CreateView();
    res &= TmListStore::CreateView();
    res &= SyListStore::CreateView();
    res &= MdListStore::CreateView();
    res &= MpListStore::CreateView();
    res &= GrListStore::CreateView();
    res &= StListStore::CreateView();
    res &= RkListStore::CreateView();
    res &= MtListStore::CreateView();
    res &= XxListStore::CreateView();
    res &= UpListStore::CreateView();
    res &= RpListStore::CreateView();
    
    res &= LtEntryStore::CreateView();
    res &= NmEntryStore::CreateView();
    res &= NtEntryStore::CreateView();
    res &= TmEntryStore::CreateView();
    res &= StEntryStore::CreateView();
    res &= TbEntryStore::CreateView();
    res &= RkEntryStore::CreateView();
    res &= MtEntryStore::CreateView();
    
    res &= ReportStore::CreateView();   

    // And create / update roles
    res &= CreateRoles();
    
    EnableAllTriggers(true);
  }

  if (res)
    defaultConnection->Commit();
  else
    defaultConnection->Rollback();

  return res;
}


bool TTDbse::EnableAllTriggers(bool enable)
{
  if (!defaultConnection)
    return false;

  wxString trg = (enable ? "ENABLE TRIGGER ON " : "DISABBLE TRIGGER ON ");
  wxString sql = 
    "SELECT TBL.name AS TableName, Schema_name(TBL.schema_id) AS Table_SchemaName, TRG.name AS TriggerName "
    "  FROM sys.triggers TRG INNER JOIN sys.tables TBL ON TBL.OBJECT_ID = TRG.parent_id AND TBL.is_ms_shipped=0 "
  ;

  wxChar table[64], schema[64], name[64];

  Statement *stmtPtr = defaultConnection->CreateStatement();
  ResultSet *resPtr = stmtPtr->ExecuteQuery(sql);

  std::list<wxString> triggers;
  while (resPtr->Next())
  {
    resPtr->GetData(1, table, sizeof(table) / sizeof(table[0]));
    resPtr->GetData(2, schema, sizeof(schema) / sizeof(schema[0]));
    resPtr->GetData(3, name, sizeof(name) / sizeof(name[0]));

    wxString trg = wxString::Format("%s TRIGGER %s ON %s.%s", enable ? "ENABLE" : "DISABLE", name, schema, table);
    triggers.push_back(trg);
  }

  stmtPtr->Close();

  delete resPtr;
  delete stmtPtr;

  stmtPtr = defaultConnection->CreateStatement();

  for (auto it : triggers)
    stmtPtr->Execute(it);

  stmtPtr->Close();
  delete stmtPtr;

  return true;
}


// -----------------------------------------------------------------------
Connection * TTDbse::GetDefaultConnection() 
{
  if (!defaultConnection)
    return 0;

  if (defaultConnection->IsValid())
    return defaultConnection;

  try 
  {
    defaultConnection->Close();
  }
  catch (SQLException &)
  {
    // Nothing
  }

  Connection *conn = GetNewConnection();
  if (!conn)
    return 0;

  delete defaultConnection;
  defaultConnection = conn;

  return defaultConnection;
}

// -----------------------------------------------------------------------
Connection * TTDbse::GetNewConnection()
{
  if (!defaultConnection)
    return 0;

  try
  {
    Connection * connPtr = DriverManager::instance()->
        GetConnection(strDsn, strUser, strPwd);

    // Nicht per Default AUTO_COMMIT auf false setzen,
    // weil sonst jedes SELECT eine Transaktion startet
    // connPtr->SetAutoCommit(false);

    return connPtr;
  }
  catch (SQLException &e)
  {
    infoSystem.Exception(wxString("New Connection "), e);
    return 0;
  }
}


// -----------------------------------------------------------------------
std::list<wxString> TTDbse::ListServers() const
{
  std::list<wxString> result;
  
  HENV hEnv = SQL_NULL_HENV;
  HDBC hDbc = SQL_NULL_HDBC;
  
  SQLSMALLINT nBufSize = 30000;    
	SQLSMALLINT nReqBufSize = 0;
	TCHAR	*lpFetchBuf = new TCHAR[nBufSize];
	memset(lpFetchBuf, 0, nBufSize * sizeof(TCHAR));

  // __try / __finally ist mit std::list nicht moeglich.
  if (SQLAllocEnv(&hEnv) == SQL_ERROR)
    goto exit;
    
  if (SQLAllocConnect(hEnv, &hDbc) == SQL_ERROR)
    goto exit;
    
  if (SQLSetConnectAttr(hDbc, SQL_COPT_SS_BROWSE_CONNECT, 
        (SQLPOINTER) SQL_MORE_INFO_NO, SQL_IS_UINTEGER) == SQL_ERROR)
    goto exit;

  // Fuer grosse Netzwerke    
  if (false && SQLSetConnectAttr(hDbc, SQL_COPT_SS_BROWSE_CACHE_DATA, 
        (SQLPOINTER) SQL_CACHE_DATA_YES, SQL_IS_INTEGER) == SQL_ERROR)
    goto exit;

  // Eigentlich muesste man den Fall behandeln, dass der Buffer nicht ausreicht 
  // SQLBrowseConnect hat einen Bug, fuer den es aber von MS nur einen Hotfix gibt.
  try 
  {   
	  if (SQLBrowseConnect(hDbc, (SQLTCHAR *) _T("Driver=SQL Server"), SQL_NTS,
	        (SQLTCHAR *) lpFetchBuf, nBufSize, &nReqBufSize) == SQL_NEED_DATA )
	  {
	      TCHAR *start = _tcschr(lpFetchBuf, '{');
	      TCHAR *end   = (start ? _tcschr(start, '}') : NULL);
  	    
	      for (TCHAR *ptr = start + 1; ptr < end; ptr++)
	      {
	        if (*ptr == ',')
	        {
	          *ptr = '\0';
	          result.push_back(wxString(start+1));
	          start = ptr;
	          ptr = start + 1;
	        }
	      }
	  }
	}
	catch (...) 
	{
	  // Nothing
	}
    
exit:    
  
  if (hDbc != SQL_NULL_HDBC)
    SQLFreeConnect(&hDbc);
    
  if (hEnv != SQL_NULL_HENV)
    SQLFreeEnv(&hEnv);      
    
  delete[] lpFetchBuf;
  
  return result;
}


// -----------------------------------------------------------------------
std::list<wxString> TTDbse::ListDatabases(const wxString &server, const wxString &connStr) const
{
  std::list<wxString>  result;
  
  wxString  masterStr = connStr.IsEmpty() ?
      "DRIVER=SQL Server;SERVER="+server+";Trusted_Connection=Yes;TrustServerCertificate=Yes;" :
      connStr;
      
  Connection *masterConnection = 0;
  Statement  *stmtPtr = 0;
  ResultSet  *resPtr = 0;
  
  try
  {    
    masterConnection = DriverManager::instance()->GetConnection(masterStr, "", "");
  }
  catch(SQLException &e)
  {
	  infoSystem.Exception("Connect to master database", e);
    return result;
  }

  if (masterConnection == NULL)
  {
    return result;
  }
    
  try
  {
    stmtPtr = masterConnection->CreateStatement();
    resPtr = stmtPtr->ExecuteQuery("SELECT name FROM sys.databases");
  }
  catch(SQLException &e)
  {
    infoSystem.Exception("SELECT name FROM sys.databases", e);
    resPtr = 0;
  }
  
  if (resPtr)
  {
    while (resPtr->Next())
    {
      wxChar  tmp[100];
      if (resPtr->GetData(1, tmp, 100))
      {
        // Ausnahmen definieren
        if (false && !wxStrcmp(tmp, wxT("master")))
          continue;
        if (!wxStrcmp(tmp, wxT("model")))
          continue;
        if (!wxStrcmp(tmp, wxT("msdb")))
          continue;
        if (!wxStrcmp(tmp, wxT("pubs")))
          continue;
        if (!wxStrcmp(tmp, wxT("tempdb")))
          continue;
        if (!wxStrcmp(tmp, wxT("Northwind")))
          continue;

        // ReportServer databases
        if (!wxStrcmp(tmp, wxT("ReportServer")))
          continue;
        if (!wxStrcmp(tmp, wxT("ReportServerTempDB")))
          continue;

        result.push_back(wxString(tmp));
      }
    }
  }
  
  delete resPtr;
  delete stmtPtr;
  delete masterConnection;
  
  return result; 
}

// -----------------------------------------------------------------------
bool  TTDbse::BackupDatabase(const wxString &fileName)
{
  if (!defaultConnection)  
    return false;
    
  wxChar *savePtr = NULL;
  wxChar *tmp = wxStrdup(strDsn.wx_str());
  wxChar *ptr = wxStrtok(tmp, wxT(";"), &savePtr);
  while (ptr && wxStrncmp("DATABASE=", ptr, wxStrlen("DATABASE=")))
    ptr = wxStrtok((wxChar *) NULL, wxT(";"), &savePtr);
    
  if (ptr == NULL)
    return false;
    
  wxString name = (ptr + wxStrlen("DATABASE="));
  free(tmp);

  if (!IsBackupAllowed(name))
  {
    infoSystem.Error(_("User %s is missing the permission BACKUP DATABASE on database %s"),
                     GetUsername().wx_str(), name.wx_str());
    return false;
  }

  // Entfernter Server: Backup am Server und Datei per SQL holen.
  // fileName ist dann ein Pfad am Client.
  if (!IsLocal())
    return BackupRemoteDatabase(fileName);
    
  Statement *stmt = defaultConnection->CreateStatement();
  
  wxString str = 
  "BACKUP DATABASE " + name + " TO DISK = '" + fileName + "' WITH INIT, SKIP";
 
  try
  {
    stmt->ExecuteUpdate(str);
  }
  catch (SQLException &e)
  {
    infoSystem.Exception(str, e);
    
    delete stmt;
    return false;
  } 
    
  delete stmt;
  return true;
}


// -----------------------------------------------------------------------
// Backup einer Datenbank auf einem entfernten Server:
// Das Backup wird am Server im Verzeichnis der DB-Datei als <db>-<Rechner>.bak
// erstellt und dann per OPENROWSET ueber die Verbindung nach localFile kopiert.
// Der Rechnername vermeidet Kollisionen mit dem regelmaessigen Backup am Server
// (<db>.bak, <db>.<n>.bak) und mit anderen Clients und zeigt, wer eine evtl.
// uebrig gebliebene Datei erstellt hat.
// Benoetigt: BACKUP DATABASE und ADMINISTER BULK OPERATIONS (bulkadmin),
// zum Loeschen am Server sysadmin (sonst bleibt die Datei liegen).
bool  TTDbse::BackupRemoteDatabase(const wxString &localFile)
{
  if (!defaultConnection)
    return false;

  // BACKUP DATABASE wurde schon in BackupDatabase geprueft
  wxString name = GetDatabase();
  if (name.IsEmpty())
    return false;

  // Die Datei wird per OPENROWSET(BULK ...) vom Server geholt
  if (!IsBulkOperationAllowed())
  {
    infoSystem.Error(_("User %s is missing the server permission ADMINISTER BULK OPERATIONS"),
                     GetUsername().wx_str());
    return false;
  }

  Statement *stmtPtr = NULL;
  ResultSet *resPtr  = NULL;
  wxString   str;
  wxString   serverFile;
  bool       ok = false;

  try
  {
    // 1) Verzeichnis der DB-Datei am Server
    stmtPtr = defaultConnection->CreateStatement();
    str = "SELECT physical_name FROM sys.database_files WHERE type = 0";
    resPtr = stmtPtr->ExecuteQuery(str);

    wxChar mdf[MAX_PATH + 1] = {0};
    if (resPtr->Next() && resPtr->GetData(1, mdf, sizeof(mdf)) && !resPtr->WasNull())
    {
      wxString host = wxGetHostName();
      if (host.IsEmpty())
        host = "REMOTE";
      host.Replace("'", "");   // wird in SQL-String eingesetzt

      // Server-Pfad ist immer Windows-Syntax
      wxFileName fn(mdf, wxPATH_WIN);
      fn.SetFullName(name + "-" + host.Upper() + ".bak");
      serverFile = fn.GetFullPath(wxPATH_WIN);
    }

    delete resPtr;
    resPtr = NULL;
    delete stmtPtr;
    stmtPtr = NULL;

    if (!serverFile.IsEmpty())
    {
      // 2) Backup am Server
      stmtPtr = defaultConnection->CreateStatement();
      str = "BACKUP DATABASE [" + name + "] TO DISK = N'" + serverFile + "' WITH COPY_ONLY, INIT, SKIP";
      stmtPtr->ExecuteUpdate(str);
      delete stmtPtr;
      stmtPtr = NULL;

      // 3) Datei ueber die Verbindung lesen und lokal schreiben
      stmtPtr = defaultConnection->CreateStatement();
      str = "SELECT BulkColumn FROM OPENROWSET(BULK N'" + serverFile + "', SINGLE_BLOB) AS b";
      resPtr = stmtPtr->ExecuteQuery(str);

      wxFFileOutputStream out(localFile);
      ok = out.IsOk() && resPtr->Next() && resPtr->GetData(1, out);
      ok = out.Close() && ok;
    }
  }
  catch (SQLException &e)
  {
    infoSystem.Exception(str, e);
    ok = false;
  }

  delete resPtr;
  delete stmtPtr;

  // 4) Aufraeumen am Server (braucht sysadmin; Fehler ignorieren)
  if (!serverFile.IsEmpty())
  {
    stmtPtr = defaultConnection->CreateStatement();
    try
    {
      stmtPtr->ExecuteUpdate("EXEC master.sys.xp_delete_file 0, N'" + serverFile + "'");
    }
    catch (SQLException &)
    {
    }
    delete stmtPtr;
  }

  if (!ok && wxFileExists(localFile))
    wxRemoveFile(localFile);

  return ok;
}


bool  TTDbse::RestoreDatabase(const wxString &fileName, const wxString &dir)
{
  wxChar *savePtr = NULL;
  wxChar *tmp = wxStrdup(strDsn.wx_str());
  wxChar *ptr = wxStrtok(tmp, wxT(";"), &savePtr);
  while (ptr && wxStrncmp("DATABASE=", ptr, wxStrlen("DATABASE=")))
    ptr = wxStrtok(NULL, wxT(";"), &savePtr);
    
  if (ptr == NULL)
    return false;
    
  wxString name = (ptr + wxStrlen("DATABASE="));
  free(tmp);

  // RESTORE braucht exclusiv access, daher die Defaultverbindung
  // schliessen. Wenn weitere Verbindungen offen sind, gibt es 
  // eine Fehlermeldung. 
  if (defaultConnection)
    defaultConnection->Close();
  
  delete defaultConnection;
  
  defaultConnection = NULL;
  
  wxString  masterStr = 
    "DATABASE=master;DRIVER=SQL Server;SERVER=(local);Trusted_Connection=Yes;";

  Connection *masterConnection = 
    DriverManager::instance()->GetConnection(masterStr, strUser, strPwd);

  if (!masterConnection)  
    return false;
    
  Statement *stmt = masterConnection->CreateStatement();
  
  char *cwd = _getcwd(NULL, _MAX_PATH);
  wxString path = wxString(cwd) + "\\" + dir;
  
  free(cwd);
  
  wxString str = 
  "RESTORE DATABASE " + name + " FROM DISK = '" + fileName + "' " // WITH REPLACE
  "WITH MOVE 'tt32_dat' TO '" + path + "\\tt32_dat.mdf', "
  "     MOVE 'tt32_log' TO '" + path + "\\tt32_log.ldf', "
  "     REPLACE";
 
  try
  {
    stmt->ExecuteUpdate(str);
  }
  catch (SQLException &e)
  {
    infoSystem.Exception(str, e);
    
    delete stmt;

    // Open database again, but don't show error
    OpenDatabase(strDsn, false);

    return false;
  } 
    
  delete stmt;

  // Datenbank "offiziell" oeffnen, um das Schema nachzuziehen
  return OpenDatabase(strDsn, true);
}


wxString TTDbse::GetServer() const
{
  return GetDsnPart("SERVER");
}


wxString TTDbse::GetDatabase() const
{
  return GetDsnPart("DATABASE");
}

bool TTDbse::IsWindowsAuthenticaton() const
{
  return GetDsnPart("TRUSTED_CONNECTION").IsSameAs("yes", false);
}

wxString TTDbse::GetUsername() const
{
  return GetDsnPart("UID");
}

wxString TTDbse::GetPassword() const
{
  return GetDsnPart("PWD");
}


wxString TTDbse::GetDsnPart(const wxString &part) const
{
  wxString search = part.Upper() + "=";
  wxArrayString parts = wxStringTokenize(strDsn, ";");

  for (unsigned idx = 0; idx < parts.GetCount(); idx++)
  {
    if (parts[idx].Upper().StartsWith(search))
      return parts[idx].SubString(search.Length(), -1);
  }

  return "";
}


// -----------------------------------------------------------------------
bool TTDbse::IsScheduled() const
{
  long count = MtListStore().CountScheduledMatches();
  return count > 0;
}


bool TTDbse::IsStarted() const
{
  long countScheduled = MtListStore().CountScheduledMatches();
  long countFinished = MtListStore().CountFinishedMatches();

  return (countFinished > 0) && (countFinished < countScheduled);
}


bool TTDbse::IsFinished() const
{
  long countScheduled = MtListStore().CountScheduledMatches();
  long countFinished = MtListStore().CountFinishedMatches();

  // To avoid the unlikely situation that matches are finished but not scheduled
  return (countScheduled > 0) && (countFinished >= countScheduled);
}


bool TTDbse::IsBackupAllowed(const wxString &name)
{
  bool allowed = false;
  if (!defaultConnection)
    return false;

  Statement* stmtPtr = defaultConnection->CreateStatement();
  ResultSet* resPtr;

  wxString str =
    "SELECT HAS_PERMS_BY_NAME('" + name + "', 'DATABASE', 'BACKUP DATABASE') FROM sys.databases";

  try
  {
    resPtr = stmtPtr->ExecuteQuery(str);
  }
  catch (SQLException& e)
  {
    infoSystem.Exception(str, e);
    resPtr = nullptr;
  }

  if (!resPtr || !resPtr->Next() || !resPtr->GetData(1, allowed))
    allowed = false;

  delete resPtr;
  delete stmtPtr;

  return allowed;
}


// Darf der User OPENROWSET(BULK ...) verwenden? Server-Recht
// ADMINISTER BULK OPERATIONS (bulkadmin, sysadmin oder direktes GRANT)
bool TTDbse::IsBulkOperationAllowed()
{
  bool allowed = false;
  if (!defaultConnection)
    return false;

  Statement* stmtPtr = defaultConnection->CreateStatement();
  ResultSet* resPtr;

  wxString str =
    "SELECT HAS_PERMS_BY_NAME(NULL, NULL, 'ADMINISTER BULK OPERATIONS')";

  try
  {
    resPtr = stmtPtr->ExecuteQuery(str);
  }
  catch (SQLException& e)
  {
    infoSystem.Exception(str, e);
    resPtr = nullptr;
  }

  if (!resPtr || !resPtr->Next() || !resPtr->GetData(1, allowed) || resPtr->WasNull())
    allowed = false;

  delete resPtr;
  delete stmtPtr;

  return allowed;
}