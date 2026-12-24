# tink-winky

In this readme, we will learn more about the windows operating system. I am not a big fan of Windows OS as at 42, we either use Linux or MacOS. Anyways, to complete this project, we must learn about the API and how Windows handle services. In Linux, it's a different approach using SystemD, SystemV or Init and what we call daemons.

Now, the API is split into two separate flows:

1. service-management flow

- OpenSCManager: open the SCM database (it gives you a handle to the manager)
- CreateService (install verb)
- OpenService (start / stop / delete)
- CloseServiceHandle (release handles)

Note: every handle must be closed when done.

2. Grabbing a system identity

Once the service is created and is running, we need a SYSTEM id so that we can launch it.
So, we have the following functions to use:

- OpenProcessToken: get SYSTEM token (winlogon)
- DuplicateTokenEx: duplicate into primary token
- CreateProcessAsUser: launch the service as a SYSTEM

Both flows follow the same pattern: open a handle → act through it → close it

---

# what we building today ;)

1. SVC - an executable that will take in one arguemnt:
    - Install
    - Start
    - Stop
    - Delete