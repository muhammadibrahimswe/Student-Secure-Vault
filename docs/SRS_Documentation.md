# Secure Student Vault — Software Requirements Specification (SRS)

> **Version:** 1.0  
> **Date:** November 2026  
> **Author:** OOP Semester Project  
> **Language:** C++17  
> **Platform:** Windows (Console Application)

---

## Table of Contents

1. [Introduction](#1-introduction)
2. [System Overview](#2-system-overview)
3. [Project Structure](#3-project-structure)
4. [OOP Concepts Demonstrated](#4-oop-concepts-demonstrated)
5. [Class Architecture](#5-class-architecture)
6. [Class Descriptions](#6-class-descriptions)
7. [System Flow](#7-system-flow)
8. [Data Storage Design](#8-data-storage-design)
9. [Security Design](#9-security-design)
10. [User Interface Design](#10-user-interface-design)
11. [Use Cases](#11-use-cases)
12. [Build & Run Instructions](#12-build--run-instructions)
13. [Technical Specifications](#13-technical-specifications)

---

## 1. Introduction

### 1.1 Purpose
Secure Student Vault (SSV) is a console-based offline encrypted document locker designed for students. It allows users to securely import, encrypt, store, search, restore, and delete personal files using a simple and educational codebase that demonstrates core Object-Oriented Programming (OOP) concepts.

### 1.2 Scope
- User registration and login with password hashing
- File encryption and decryption using a key-based byte shift cipher
- File import, restore, re-encrypt, and delete operations
- Category management for organizing files
- Activity logging per user (encryption/decryption history)
- Search functionality (by name, category, date)
- Vault usage statistics dashboard
- Visually appealing console UI with colors, sounds, and ASCII art

### 1.3 Key Features

| Feature | Description |
|---------|-------------|
| 🔐 Encryption | Key-based byte shift cipher (Caesar-style) for file protection |
| 👤 Per-User Folders | Each user gets their own folder with credentials and activity log |
| 📁 File Import | Read any file, encrypt it, store with randomized name |
| 🔓 File Restore | Decrypt and save to `data/recovered/` folder |
| 🔄 Re-Encrypt | Move recovered files back into the vault |
| 🗑️ File Delete | Permanently remove files from vault |
| 🔍 Search | Find files by name, category, or date |
| 📊 Statistics | View vault usage summary |
| 🎨 Console UI | Colored output, ASCII art, sound effects |

---

## 2. System Overview

```mermaid
flowchart TD
    A["User Launches ssv.exe"] --> B["Welcome Screen + Animation"]
    B --> C{"Main Menu"}
    C -->|Register| D["Create Account"]
    C -->|Login| E["Authenticate User"]
    C -->|Exit| F["Goodbye Screen"]
    D --> C
    E -->|Success| G{"Vault Dashboard"}
    E -->|Fail| C
    G -->|Import| H["Encrypt & Store File"]
    G -->|View| I["Show Vault Files Table"]
    G -->|Search| J["Search by Name/Category/Date"]
    G -->|Restore| K{"Restore Sub-Menu"}
    G -->|Delete| L["Delete File from Vault"]
    G -->|Categories| M["Manage Categories"]
    G -->|Statistics| N["Display Stats"]
    G -->|Logout| C
    K -->|Decrypt| O["Decrypt → Recovered Folder"]
    K -->|View Recovered| P{"View Files + Options"}
    P -->|Re-encrypt| Q["Re-encrypt → Back to Vault"]
    P -->|Dashboard| G
```

---

## 3. Project Structure

```
oop-project-vault/
│
├── include/                    ← Header files (.h)
│   ├── ConsoleUI.h             ← Header-only UI utility class
│   ├── User.h                  ← User data class
│   ├── VaultFile.h             ← Vault file metadata class
│   ├── FileProcessor.h         ← Abstract base + Encryptor/Decryptor
│   ├── MetadataManager.h       ← .meta file CRUD manager
│   ├── CategoryManager.h       ← Category management
│   ├── AuthenticationManager.h ← Registration, login, activity logging
│   ├── Vault.h                 ← Core vault engine
│   ├── StatisticsManager.h     ← Stats display
│   └── SecureStudentVault.h    ← Main application controller
│
├── src/                        ← Source files (.cpp)
│   ├── User.cpp
│   ├── VaultFile.cpp
│   ├── FileProcessor.cpp
│   ├── MetadataManager.cpp
│   ├── CategoryManager.cpp
│   ├── AuthenticationManager.cpp
│   ├── Vault.cpp
│   ├── StatisticsManager.cpp
│   ├── SecureStudentVault.cpp
│   └── main.cpp                ← Entry point
│
├── data/                       ← Runtime data (created automatically)
│   ├── users/                  ← Per-user folders
│   │   └── <username>/
│   │       ├── credentials.usr ← Login credentials
│   │       └── activity.log    ← Encryption/decryption history
│   ├── vault/                  ← Encrypted .vlt files
│   ├── metadata/               ← .meta files (file records)
│   ├── categories/             ← categories.cat file
│   └── recovered/              ← Decrypted files + .rec records
│
├── docs/
│   └── SRS_Documentation.md    ← This document
│
└── ssv.exe                     ← Compiled executable
```

---

## 4. OOP Concepts Demonstrated

### 4.1 Concept Map

```mermaid
flowchart LR
    subgraph OOP["OOP Concepts"]
        ENC["🔒 Encapsulation"]
        INH["🧬 Inheritance"]
        POL["🔄 Polymorphism"]
        ABS["📐 Abstraction"]
        COM["🧩 Composition"]
        FH["📂 File Handling"]
    end

    ENC --> U["User, VaultFile"]
    ENC --> AM["AuthenticationManager"]
    ENC --> CM["CategoryManager"]
    INH --> EP["Encryptor ← FileProcessor"]
    INH --> DP["Decryptor ← FileProcessor"]
    POL --> PR["process() method"]
    ABS --> FP["FileProcessor (abstract)"]
    COM --> V["Vault has MetadataManager"]
    COM --> V2["Vault has CategoryManager"]
    COM --> SSV["SecureStudentVault has Vault"]
    FH --> MM["MetadataManager"]
    FH --> SER["serialize() / deserialize()"]
```

### 4.2 Detailed Mapping

| OOP Concept | Where It's Used | How It Works |
|-------------|----------------|--------------|
| **Encapsulation** | `User`, `VaultFile`, `AuthenticationManager`, `CategoryManager` | All data members are `private`. Access is only through public getters/setters. Password hashing is hidden inside `AuthenticationManager`. |
| **Inheritance** | `Encryptor : FileProcessor`, `Decryptor : FileProcessor` | Both classes inherit the `encryptionKey` member and constructor from `FileProcessor`. They extend the base class with specific behavior. |
| **Polymorphism** | `FileProcessor::process()` | The `process()` method is declared as `virtual` in the base class. `Encryptor::process()` encrypts data; `Decryptor::process()` decrypts data. Same function name, different behavior depending on the object type. |
| **Abstraction** | `FileProcessor` (abstract class) | Has `= 0` pure virtual methods. You cannot create a `FileProcessor` object — you must use `Encryptor` or `Decryptor`. Hides the "how" behind the "what". |
| **Composition** | `Vault` owns `MetadataManager` + `CategoryManager` | The managers are created when `Vault` is created and destroyed when `Vault` is destroyed. The whole (Vault) owns the parts (managers). |
| **File Handling** | `serialize()`/`deserialize()`, `.meta`/`.usr`/`.cat`/`.rec` files | Objects are converted to text format and written to files. When loaded, the text is parsed back into objects. |

---

## 5. Class Architecture

### 5.1 Class Diagram

```mermaid
classDiagram
    class User {
        -string username
        -string passwordHash
        -string fullName
        -string registrationDate
        +getUsername() string
        +getPasswordHash() string
        +getFullName() string
        +getRegistrationDate() string
        +setFullName(name)
        +serialize() string
        +deserialize(data) User
    }

    class VaultFile {
        -string uniqueId
        -string originalFilename
        -string vaultFilename
        -string category
        -string uploadDate
        -string owner
        -size_t fileSize
        +getters()
        +serialize() string
        +deserialize(data) VaultFile
    }

    class FileProcessor {
        <<abstract>>
        #string encryptionKey
        +process(data)* vector~uchar~
        +getProcessType()* string
        +setKey(key)
    }

    class Encryptor {
        +process(data) vector~uchar~
        +getProcessType() string
    }

    class Decryptor {
        +process(data) vector~uchar~
        +getProcessType() string
    }

    class MetadataManager {
        -string metadataPath
        +saveFileMetadata(file)
        +loadAllMetadata(owner) vector~VaultFile~
        +loadFileMetadata(id, owner) VaultFile
        +deleteFileMetadata(id, owner)
        +fileExists(id, owner) bool
    }

    class CategoryManager {
        -vector~string~ categories
        -string categoriesFilePath
        -loadCategories()
        -saveCategories()
        -initializeDefaults()
        +addCategory(cat)
        +removeCategory(cat) bool
        +getAllCategories() vector~string~
        +selectCategory() string
    }

    class AuthenticationManager {
        -string usersPath
        -User currentUser
        -bool loggedIn
        -hashPassword(pwd) string
        -userExists(name) bool
        -saveUser(user)
        -loadUser(name) User
        +registerUser() bool
        +login() bool
        +logout()
        +logActivity(action, ...)
        +getUserFolderPath() string
    }

    class Vault {
        -string vaultPath
        -string currentUser
        -string userKey
        -MetadataManager metadataManager
        -CategoryManager categoryManager
        +importFile(path) bool
        +restoreFile(id) bool
        +deleteFile(id) bool
        +reEncryptFile(path, name) bool
        +searchByName(name) vector~VaultFile~
        +getAllFiles() vector~VaultFile~
    }

    class StatisticsManager {
        +displayStatistics(vault)$
    }

    class SecureStudentVault {
        -string basePath
        -AuthenticationManager authManager
        -Vault* vault
        +run()
    }

    class ConsoleUI {
        +setColor(c)$
        +printHeader(title)$
        +printMenu(title, options)$
        +getInput(prompt)$ string
        +getPasswordInput(prompt)$ string
        +printFileTable(rows, headers)$
        +printLogo()$
    }

    FileProcessor <|-- Encryptor : Inheritance
    FileProcessor <|-- Decryptor : Inheritance
    Vault *-- MetadataManager : Composition
    Vault *-- CategoryManager : Composition
    SecureStudentVault *-- AuthenticationManager : Composition
    SecureStudentVault o-- Vault : Aggregation
    AuthenticationManager --> User : uses
    MetadataManager --> VaultFile : manages
    Vault --> FileProcessor : uses
    SecureStudentVault --> ConsoleUI : uses
    StatisticsManager --> Vault : reads
```

### 5.2 Inheritance Hierarchy

```mermaid
flowchart TD
    FP["FileProcessor (Abstract Base)"]
    FP -->|inherits| ENC["Encryptor"]
    FP -->|inherits| DEC["Decryptor"]

    style FP fill:#ff6b6b,color:#fff
    style ENC fill:#51cf66,color:#fff
    style DEC fill:#339af0,color:#fff
```

### 5.3 Composition Relationships

```mermaid
flowchart LR
    SSV["SecureStudentVault"]
    SSV -->|"HAS-A"| AM["AuthenticationManager"]
    SSV -->|"HAS-A (ptr)"| V["Vault"]
    V -->|"HAS-A"| MM["MetadataManager"]
    V -->|"HAS-A"| CM["CategoryManager"]
    AM -->|"HAS-A"| U["User"]

    style SSV fill:#845ef7,color:#fff
    style V fill:#ff922b,color:#fff
    style AM fill:#20c997,color:#fff
```

---

## 6. Class Descriptions

### 6.1 ConsoleUI (Header-Only)
A utility class with all `static` methods for console visual effects. Handles colored output (`SetConsoleTextAttribute`), ASCII art logo, sound effects (`Beep`), password masking (`_getch`), formatted tables, and loading animations. All methods use `std::` prefix since it coexists with `<windows.h>`.

### 6.2 User
A simple data class representing a registered user. Demonstrates **Encapsulation**: all 4 data members are private with public getters. Supports serialization to key=value text format for file storage.

### 6.3 VaultFile
Represents metadata of an encrypted file in the vault. Has 7 private fields (ID, original name, vault name, category, date, owner, size). Demonstrates **Encapsulation** and **File Handling** through serialize/deserialize.

### 6.4 FileProcessor / Encryptor / Decryptor
Demonstrates **Abstraction**, **Inheritance**, and **Polymorphism**:
- `FileProcessor` is an abstract base class with pure virtual `process()` method
- `Encryptor` overrides `process()` to encrypt using a key-based byte shift cipher
- `Decryptor` overrides `process()` to decrypt (exact reverse of encryption)

### 6.5 MetadataManager
Manages persistent storage of `.meta` files on disk. Each imported file gets a `.meta` file containing its serialized `VaultFile` data. Demonstrates **Encapsulation** and **File Handling**.

### 6.6 CategoryManager
Manages file categories with default categories (Academic, Assignments, Projects, etc.). Categories are stored in `categories.cat`. Demonstrates **Encapsulation** with private load/save helpers.

### 6.7 AuthenticationManager
Handles user registration, login, and activity logging. Each user gets a personal folder (`data/users/<username>/`) containing:
- `credentials.usr` — serialized User object
- `activity.log` — records of all encrypt/decrypt/re-encrypt operations with timestamps

### 6.8 Vault
The core engine. Uses **Composition** (HAS-A MetadataManager + CategoryManager). Handles:
- Importing files (read → encrypt → store as .vlt)
- Restoring files (read .vlt → decrypt → save to recovered/)
- Re-encrypting recovered files back into the vault
- Deleting files permanently
- Searching by name/category/date

### 6.9 StatisticsManager
A utility class with a single static method that displays vault usage statistics (total files, storage used, most used category).

### 6.10 SecureStudentVault
The main application controller. Uses **Composition** to orchestrate all other classes. Contains the welcome screen, login menu, dashboard, and all feature handler methods.

---

## 7. System Flow

### 7.1 File Encryption Flow

```mermaid
sequenceDiagram
    participant U as User
    participant SSV as SecureStudentVault
    participant V as Vault
    participant E as Encryptor
    participant MM as MetadataManager
    participant AM as AuthenticationManager

    U->>SSV: Select "Import File"
    SSV->>U: Ask for file path
    U->>SSV: Enter path
    SSV->>V: importFile(path)
    V->>V: Read file in binary mode
    V->>V: Select category
    V->>E: process(fileData)
    E->>E: Compute shift = keyChar + (i % 50)
    E->>E: Shift each byte forward (+ shift)
    E-->>V: Return encrypted data
    V->>V: Generate random .vlt filename
    V->>V: Write encrypted data to vault/
    V->>MM: saveFileMetadata(vaultFile)
    MM->>MM: Write .meta file to disk
    V-->>SSV: Return success
    SSV->>AM: logActivity("ENCRYPTED", ...)
    AM->>AM: Append to activity.log
    SSV->>U: Show success message
```

### 7.2 File Decryption Flow

```mermaid
sequenceDiagram
    participant U as User
    participant SSV as SecureStudentVault
    participant V as Vault
    participant D as Decryptor
    participant MM as MetadataManager

    U->>SSV: Select "Decrypt File"
    SSV->>V: getAllFiles()
    V-->>SSV: Return file list
    SSV->>U: Show files to choose
    U->>SSV: Select file #
    SSV->>V: restoreFile(fileId)
    V->>MM: loadFileMetadata(id)
    V->>V: Read .vlt file (binary)
    V->>D: process(encryptedData)
    D->>D: Shift each byte backward (- shift)
    D-->>V: Return decrypted data
    V->>V: Save to data/recovered/
    V->>V: Create .rec record file
    V->>V: Delete .vlt + .meta from vault
    V-->>SSV: Return success
    SSV->>U: Show success + file location
```

### 7.3 Re-Encryption Flow

```mermaid
sequenceDiagram
    participant U as User
    participant SSV as SecureStudentVault
    participant V as Vault
    participant E as Encryptor

    U->>SSV: View Recovered → Re-encrypt
    SSV->>U: Show recovered files list
    U->>SSV: Select file to re-encrypt
    SSV->>V: reEncryptFile(path, name)
    V->>V: Read recovered file (binary)
    V->>V: Select new category
    V->>E: process(fileData)
    E-->>V: Return encrypted data
    V->>V: Write new .vlt to vault/
    V->>V: Save new .meta record
    V->>V: Delete file + .rec from recovered/
    V-->>SSV: Return success
    SSV->>U: File moved back to vault
```

---

## 8. Data Storage Design

### 8.1 Directory Layout

```mermaid
flowchart TD
    ROOT["data/"]
    ROOT --> USERS["users/"]
    ROOT --> VAULT["vault/"]
    ROOT --> META["metadata/"]
    ROOT --> CAT["categories/"]
    ROOT --> REC["recovered/"]

    USERS --> U1["ibo/"]
    U1 --> CRED["credentials.usr"]
    U1 --> LOG["activity.log"]

    VAULT --> V1["A3F8B2C1.vlt"]
    VAULT --> V2["7E4D9A0F.vlt"]

    META --> M1["17329847231234.meta"]
    META --> M2["17329847565678.meta"]

    CAT --> CF["categories.cat"]

    REC --> RF["Resume.pdf"]
    REC --> RR["Resume.pdf.rec"]
```

### 8.2 File Formats

**credentials.usr** (key=value text):
```
USERNAME=ibo
PASSWORD_HASH=a1b2c3d4e5f6a7b8
FULL_NAME=Ibrahim Khan
REG_DATE=2026-11-30
```

**activity.log** (append-only text):
```
=== Activity Log for ibo ===
ACCOUNT_CREATED=2026-11-30
FULL_NAME=Ibrahim Khan
========================================
LOGIN=2026-11-30 01:30:45
---
ACTION=ENCRYPTED
TIMESTAMP=2026-11-30 01:31:12
ORIGINAL_NAME=Resume.pdf
VAULT_NAME=A3F8B2C1.vlt
CATEGORY=Career
FILE_SIZE=245760
---
ACTION=DECRYPTED
TIMESTAMP=2026-11-30 01:35:00
ORIGINAL_NAME=Resume.pdf
VAULT_NAME=A3F8B2C1.vlt
CATEGORY=Career
FILE_SIZE=245760
```

**.meta file** (key=value text):
```
ID=17329847231234
ORIGINAL_NAME=Resume.pdf
VAULT_NAME=A3F8B2C1.vlt
CATEGORY=Career
UPLOAD_DATE=2026-11-30
OWNER=ibo
FILE_SIZE=245760
```

**.rec file** (recovery record):
```
ORIGINAL_NAME=Resume.pdf
VAULT_NAME=A3F8B2C1.vlt
CATEGORY=Career
DECRYPT_DATE=2026-11-30
FILE_SIZE=245760
OWNER=ibo
```

---

## 9. Security Design

### 9.1 Password Hashing

Passwords are never stored in plain text. A dual-DJB2 hash algorithm is used:

```
hash1 = 5381
hash2 = 52711
for each character c in password:
    hash1 = hash1 * 33 + c
    hash2 = hash2 * 33 + c
output = hex(hash1) + hex(hash2)  → 16-character hex string
```

### 9.2 File Encryption Algorithm

A beginner-friendly key-based byte shift cipher (modified Caesar cipher for bytes `0–255`) is used:

```mermaid
flowchart LR
    subgraph Encrypt
        A["Original Byte"] --> B["Pick keyChar = key[i % len]"]
        B --> C["shift = keyChar + (i % 50)"]
        C --> D["Encrypted Byte = data[i] + shift"]
    end
```

**Encryption (per byte):**
1. Pick key character: `keyChar = key[i % key.length()]`
2. Add position offset: `shift = keyChar + (i % 50)`
3. Shift forward: `encrypted = data[i] + shift` (wraps modulo 256 in `unsigned char`)

**Decryption (per byte — exact reverse):**
1. Compute the exact same `shift = keyChar + (i % 50)`
2. Shift backward: `decrypted = data[i] - shift`

### 9.3 Security Features

| Feature | Implementation |
|---------|---------------|
| Password masking | Input displayed as `*` using `_getch()` |
| Password hashing | Dual-DJB2 (`hash * 33 + char`) → 16-hex-char digest |
| File encryption | Key-based byte shift cipher (`data[i] + shift`) |
| Randomized storage | Files stored with random hex filenames (.vlt) |
| Per-user isolation | Each user only sees their own files |

---

## 10. User Interface Design

### 10.1 Menu Structure

```mermaid
flowchart TD
    MAIN["Main Menu"]
    MAIN --> REG["1. Register"]
    MAIN --> LOG["2. Login"]
    MAIN --> EXIT["3. Exit"]

    LOG --> DASH["Vault Dashboard"]
    DASH --> IMP["1. Import File"]
    DASH --> VIEW["2. View Vault Files"]
    DASH --> SEARCH["3. Search File"]
    DASH --> REST["4. Restore File"]
    DASH --> DEL["5. Delete File"]
    DASH --> CATS["6. Manage Categories"]
    DASH --> STATS["7. View Statistics"]
    DASH --> LOUT["8. Logout"]

    REST --> DEC["1. Decrypt a File"]
    REST --> VREC["2. View Recovered Files"]
    REST --> BACK["3. Back to Dashboard"]

    VREC --> REENC["1. Re-encrypt a File"]
    VREC --> TODASH["2. Back to Dashboard"]

    SEARCH --> SN["1. Search by Name"]
    SEARCH --> SC["2. Search by Category"]
    SEARCH --> SD["3. Search by Date"]
    SEARCH --> SB["4. Back"]

    CATS --> CV["1. View All Categories"]
    CATS --> CA["2. Add New Category"]
    CATS --> CR["3. Remove Category"]
    CATS --> CB["4. Back to Dashboard"]
```

### 10.2 UI Features

| Feature | Implementation |
|---------|---------------|
| Colors | `SetConsoleTextAttribute()` — 16 colors |
| ASCII Art | Figlet-style "SecureStudent VAULT v1.0" logo |
| Sound Effects | `Beep()` — success, error, notification chimes |
| Loading Animation | Dot-by-dot animation with 300ms delay |
| Password Masking | Characters shown as `*` using `_getch()` |
| File Tables | Auto-width columns with header separators |
| Status Messages | `[+]` success, `[X]` error, `[!]` warning, `[i]` info |

---

## 11. Use Cases

### UC-01: Register New Account
| Field | Detail |
|-------|--------|
| **Actor** | Student |
| **Precondition** | Username not already taken |
| **Flow** | Enter username → Enter full name → Enter password (min 6 chars) → Confirm password → Account created with personal folder |
| **Result** | `data/users/<username>/credentials.usr` and `activity.log` created |

### UC-02: Import and Encrypt File
| Field | Detail |
|-------|--------|
| **Actor** | Logged-in student |
| **Precondition** | File exists at given path |
| **Flow** | Enter file path → Select category → File read in binary → Encrypted → Stored as random .vlt name → Metadata saved |
| **Result** | Encrypted file in `data/vault/`, metadata in `data/metadata/`, event logged in `activity.log` |

### UC-03: Decrypt and Restore File
| Field | Detail |
|-------|--------|
| **Actor** | Logged-in student |
| **Precondition** | File exists in vault |
| **Flow** | Select file from list → Decrypted → Saved to `data/recovered/` → .rec record created → Original .vlt and .meta deleted |
| **Result** | Decrypted file available in `data/recovered/`, event logged |

### UC-04: Re-Encrypt Recovered File
| Field | Detail |
|-------|--------|
| **Actor** | Logged-in student |
| **Precondition** | File exists in recovered folder |
| **Flow** | View recovered files → Select re-encrypt → Pick file → Select category → File encrypted back to vault → Removed from recovered |
| **Result** | File back in vault with new .vlt name, event logged as RE-ENCRYPTED |

### UC-05: Search Files
| Field | Detail |
|-------|--------|
| **Actor** | Logged-in student |
| **Flow** | Choose search type (name/category/date) → Enter search term → Results displayed in table |
| **Result** | Matching files shown with ID, name, category, date, size |

---

## 12. Build & Run Instructions

### 12.1 Requirements
- **Compiler:** g++ (MinGW/MSYS2) with C++17 support
- **OS:** Windows 10/11
- **No external dependencies** — only standard library + Windows API

### 12.2 Compile Command
```bash
g++ -std=c++17 -O2 -w -I include src/User.cpp src/VaultFile.cpp src/FileProcessor.cpp src/MetadataManager.cpp src/CategoryManager.cpp src/AuthenticationManager.cpp src/Vault.cpp src/StatisticsManager.cpp src/SecureStudentVault.cpp src/main.cpp -o ssv.exe
```

### 12.3 Run
```bash
.\ssv.exe
```

### 12.4 Folder Structure After Compilation
```
oop-project-vault/
├── include/     ← 10 header files
├── src/         ← 10 source files
├── ssv.exe      ← Executable (run this)
└── data/        ← Created automatically at runtime
```

---

## 13. Technical Specifications

| Specification | Value |
|--------------|-------|
| Language | C++17 |
| Compiler | g++ (MinGW-w64 / MSYS2) |
| Platform | Windows (uses `<windows.h>`) |
| Build Size | ~340 KB |
| External Dependencies | None |
| Header Files | 10 (in `include/`) |
| Source Files | 10 (in `src/`) |
| Total Classes | 10 |
| OOP Concepts | Encapsulation, Inheritance, Polymorphism, Abstraction, Composition, File Handling |
| Encryption | Key-based byte shift cipher (`keyChar + (i % 50)`) |
| Password Hash | Dual-DJB2 (16-hex-char output) |
| File Storage | Key=value text format (.usr, .meta, .cat, .rec, .log) |
| Console Features | 16 colors, Beep sounds, ASCII art, password masking |

---

> **Note:** `using namespace std;` is used in all `.cpp` files for simplicity. Header files use the `std::` prefix to avoid conflicts with `<windows.h>` (specifically the `std::byte` vs Windows `byte` type clash in C++17).

---

*End of Document*
