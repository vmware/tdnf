/*
 * Copyright (C) 2015-2023 VMware, Inc. All Rights Reserved.
 *
 * Licensed under the GNU Lesser General Public License v2.1 (the "License");
 * you may not use this file except in compliance with the License. The terms
 * of the License are located in the COPYING file of this distribution.
 */

#include "includes.h"

#include "../llconf/nodes.h"
#include "../llconf/modules.h"
#include "../llconf/entry.h"
#include "../llconf/ini.h"


static
uint32_t
TDNFCreateCmdLineRepo(
    PTDNF pTdnf,
    PTDNF_REPO_DATA* ppRepo
    );

static
uint32_t
TDNFCreateRepoFromPath(
    PTDNF pTdnf,
    PTDNF_REPO_DATA* ppRepo,
    const char *pzsId,
    const char *pszPath
    );

static
uint32_t
TDNFCreateRepoFromDirectory(
    PTDNF pTdnf,
    PTDNF_REPO_DATA* ppRepo,
    const char *pzsId,
    const char *pszPath
    );

static
uint32_t
TDNFCreateRepo(
    PTDNF pTdnf,
    PTDNF_REPO_DATA* ppRepo,
    const char *pszId
    );

static
uint32_t
TDNFRepoConfigFromCnfTree(PTDNF pTdnf,
                          PTDNF_REPO_DATA pRepo,
                          struct cnfnode *cn_top)
{
    uint32_t dwError = 0;
    struct cnfnode *cn;

    UNUSED(pTdnf);

    for(cn = cn_top->first_child; cn; cn = cn->next)
    {
        if ((cn->name[0] == '.') || (cn->value == NULL))
            continue;

        if (strcmp(cn->name, TDNF_REPO_KEY_ENABLED) == 0)
        {
            pRepo->nEnabled = isTrue(cn->value);
        }
        else if (strcmp(cn->name, TDNF_REPO_KEY_NAME) == 0)
        {
            SET_STRING(pRepo->pszName, cn->value);
        }
        else if (strcmp(cn->name, TDNF_REPO_KEY_BASEURL) == 0)
        {
            dwError = TDNFAddStringArray(&pRepo->ppszBaseUrls, cn->value);
            BAIL_ON_TDNF_ERROR(dwError);
        }
        else if (strcmp(cn->name, TDNF_REPO_KEY_METALINK) == 0)
        {
            SET_STRING(pRepo->pszMetaLink, cn->value);
        }
        else if (strcmp(cn->name, TDNF_REPO_KEY_MIRRORLIST) == 0)
        {
            SET_STRING(pRepo->pszMirrorList, cn->value);
        }
        else if (strcmp(cn->name, TDNF_REPO_KEY_SNAPSHOT_URL) == 0)
        {
            SET_STRING(pRepo->pszSnapshotUrl, cn->value);
        }
        else if (strcmp(cn->name, TDNF_REPO_KEY_SKIP) == 0)
        {
            pRepo->nSkipIfUnavailable = isTrue(cn->value);
        }
        else if (strcmp(cn->name, TDNF_REPO_KEY_GPGCHECK) == 0)
        {
            pRepo->nGPGCheck = isTrue(cn->value);
        }
        else if (strcmp(cn->name, TDNF_REPO_KEY_GPGKEY) == 0)
        {
            dwError = TDNFAddStringArray(&pRepo->ppszUrlGPGKeys, cn->value);
            BAIL_ON_TDNF_ERROR(dwError);
        }
        else if (strcmp(cn->name, TDNF_REPO_KEY_USERNAME) == 0)
        {
            SET_STRING(pRepo->pszUser, cn->value);
        }
        else if (strcmp(cn->name, TDNF_REPO_KEY_PASSWORD) == 0)
        {
            SET_STRING(pRepo->pszPass, cn->value);
        }
        else if (strcmp(cn->name, TDNF_REPO_KEY_PRIORITY) == 0)
        {
            pRepo->nPriority = strtoi(cn->value);
        }
        else if (strcmp(cn->name, TDNF_REPO_KEY_TIMEOUT) == 0)
        {
            pRepo->nTimeout = strtoi(cn->value);
        }
        else if (strcmp(cn->name, TDNF_REPO_KEY_RETRIES) == 0)
        {
            pRepo->nRetries = strtoi(cn->value);
        }
        else if (strcmp(cn->name, TDNF_REPO_KEY_MINRATE) == 0)
        {
            pRepo->nMinrate = strtoi(cn->value);
        }
        else if (strcmp(cn->name, TDNF_REPO_KEY_THROTTLE) == 0)
        {
            pRepo->nThrottle = strtoi(cn->value);
        }
        else if (strcmp(cn->name, TDNF_REPO_KEY_SSL_VERIFY) == 0)
        {
            pRepo->nSSLVerify = isTrue(cn->value);
        }
        else if (strcmp(cn->name, TDNF_REPO_KEY_SSL_CA_CERT) == 0)
        {
            SET_STRING(pRepo->pszSSLCaCert, cn->value);
        }
        else if (strcmp(cn->name, TDNF_REPO_KEY_SSL_CLI_CERT) == 0)
        {
            SET_STRING(pRepo->pszSSLClientCert, cn->value);
        }
        else if (strcmp(cn->name, TDNF_REPO_KEY_SSL_CLI_KEY) == 0)
        {
            SET_STRING(pRepo->pszSSLClientKey, cn->value);
        }
        else if (strcmp(cn->name, TDNF_REPO_KEY_METADATA_EXPIRE) == 0)
        {
            dwError = TDNFParseMetadataExpire(
                          cn->value,
                          &pRepo->lMetadataExpire);
            BAIL_ON_TDNF_ERROR(dwError);
        }
        else if (strcmp(cn->name, TDNF_REPO_KEY_SKIP_MD_FILELISTS) == 0)
        {
            pRepo->nSkipMDFileLists = isTrue(cn->value);
        }
        else if (strcmp(cn->name, TDNF_REPO_KEY_SKIP_MD_UPDATEINFO) == 0)
        {
            pRepo->nSkipMDUpdateInfo = isTrue(cn->value);
        }
        else if (strcmp(cn->name, TDNF_REPO_KEY_SKIP_MD_OTHER) == 0)
        {
            pRepo->nSkipMDOther = isTrue(cn->value);
        }
    }


cleanup:
    return dwError;
error:
    goto cleanup;
}

uint32_t
TDNFLoadRepoData(
    PTDNF pTdnf,
    PTDNF_REPO_DATA* ppReposAll
    )
{
    uint32_t dwError = 0;
    char* pszRepoFilePath = NULL;
    PTDNF_REPO_DATA pReposAll = NULL;
    PTDNF_REPO_DATA *ppRepoNext = NULL;
    PTDNF_CONF pConf = NULL;
    struct dirent **ppDirEntries = NULL;
    int nDirEntries = -1;
    int nDirIndex = 0;
    char **ppszUrlIdTuple = NULL;
    PTDNF_REPO_DATA pRepoParsePre = NULL;
    PTDNF_REPO_DATA pRepoParseNext = NULL;
    PTDNF_REPO_DATA pRepo = NULL;
    struct cnfnode *cn_repo;
    struct cnfnode *cn;

    if(!pTdnf || !pTdnf->pConf || !pTdnf->pArgs || !ppReposAll)
    {
        dwError = ERROR_TDNF_INVALID_PARAMETER;
        BAIL_ON_TDNF_ERROR(dwError);
    }
    pConf = pTdnf->pConf;

    ppRepoNext = &pReposAll;

    dwError = TDNFCreateCmdLineRepo(pTdnf, ppRepoNext);
    BAIL_ON_TDNF_ERROR(dwError);

    ppRepoNext = &((*ppRepoNext)->pNext);

    for (cn = pTdnf->pArgs->cn_setopts->first_child; cn; cn = cn->next) {
        if(strcmp(cn->name, "repofrompath") == 0) {
            dwError = TDNFSplitStringToArray(cn->value, ",", &ppszUrlIdTuple);
            BAIL_ON_TDNF_ERROR(dwError);
            if ((ppszUrlIdTuple[0] == NULL) || ppszUrlIdTuple[1] == NULL)
            {
                dwError = ERROR_TDNF_INVALID_PARAMETER;
                BAIL_ON_TDNF_ERROR(dwError);
            }

            dwError = TDNFCreateRepoFromPath(pTdnf, ppRepoNext,
                                             ppszUrlIdTuple[0],
                                             ppszUrlIdTuple[1]);
            BAIL_ON_TDNF_ERROR(dwError);

            ppRepoNext = &((*ppRepoNext)->pNext);

            TDNF_SAFE_FREE_STRINGARRAY(ppszUrlIdTuple);
            ppszUrlIdTuple = NULL;

        } else if(strcmp(cn->name, "repofromdir") == 0) {
            dwError = TDNFSplitStringToArray(cn->value, ",", &ppszUrlIdTuple);
            BAIL_ON_TDNF_ERROR(dwError);
            if ((ppszUrlIdTuple[0] == NULL) || ppszUrlIdTuple[1] == NULL)
            {
                dwError = ERROR_TDNF_INVALID_PARAMETER;
                BAIL_ON_TDNF_ERROR(dwError);
            }
            dwError = TDNFCreateRepoFromDirectory(pTdnf, &pReposAll,
                                                  ppszUrlIdTuple[0],
                                                  ppszUrlIdTuple[1]);
            BAIL_ON_TDNF_ERROR(dwError);

            TDNF_SAFE_FREE_STRINGARRAY(ppszUrlIdTuple);
            ppszUrlIdTuple = NULL;
        }
    }

    /* sort alphabetically so repo processing order does not depend on
       filesystem readdir() order, which is not guaranteed stable */
    nDirEntries = scandir(pConf->pszRepoDir, &ppDirEntries, NULL, alphasort);
    if (nDirEntries < 0)
    {
        dwError = ERROR_TDNF_REPO_DIR_OPEN;
        BAIL_ON_TDNF_ERROR(dwError);
    }

    for (nDirIndex = 0; nDirIndex < nDirEntries; nDirIndex++)
    {
        const char *pszName = ppDirEntries[nDirIndex]->d_name;
        int nLen = strlen(pszName);
        int nLenRepoExt = strlen(TDNF_REPO_EXT);
        if (nLen <= nLenRepoExt ||
            strcmp(pszName + nLen - nLenRepoExt, TDNF_REPO_EXT))
        {
            continue;
        }

        dwError = TDNFJoinPath(
                      &pszRepoFilePath,
                      pConf->pszRepoDir,
                      pszName,
                      NULL);
        BAIL_ON_TDNF_ERROR(dwError);

        dwError = TDNFLoadReposFromFile(pTdnf, pszRepoFilePath, ppRepoNext);
        BAIL_ON_TDNF_ERROR(dwError);

        TDNF_SAFE_FREE_MEMORY(pszRepoFilePath);
        pszRepoFilePath = NULL;
        /* may have added multiple repos, go to last one */
        while (*ppRepoNext)
            ppRepoNext = &((*ppRepoNext)->pNext);
    }

    for (pRepoParsePre = pReposAll; pRepoParsePre; pRepoParsePre = pRepoParsePre->pNext) {
        for (pRepoParseNext = pRepoParsePre->pNext; pRepoParseNext; pRepoParseNext = pRepoParseNext->pNext) {
            if (!strcmp(pRepoParsePre->pszId, pRepoParseNext->pszId)) {
                pr_err("ERROR: duplicate repo id: %s\n", pRepoParsePre->pszId);
                dwError = ERROR_TDNF_DUPLICATE_REPO_ID;
                BAIL_ON_TDNF_ERROR(dwError);
            }
        }
    }

    /* Apply SSL_CERT_FILE environment variable, unless overridden by global setopt */
    if (getenv("SSL_CERT_FILE") &&
        (!pTdnf->pArgs->cn_setopts || !find_child(pTdnf->pArgs->cn_setopts, TDNF_CONF_KEY_SSL_CA_CERT))) {
        for (pRepo = pReposAll; pRepo; pRepo = pRepo->pNext) {
            TDNF_SAFE_FREE_MEMORY(pRepo->pszSSLCaCert);
            dwError = TDNFSafeAllocateString(getenv("SSL_CERT_FILE"), &pRepo->pszSSLCaCert);
            BAIL_ON_TDNF_ERROR(dwError);
        }
    }

    /* Apply per-repo and glob-pattern setopts.
     * Pass 1: glob patterns first. Pass 2: exact repo-id matches, which
     * always take precedence over globs regardless of argument order.
     * For array-valued keys (baseurl, gpgkey), the exact match resets any
     * values set by globs so it replaces rather than appends. */
    if (pTdnf->pArgs->cn_repoopts != NULL) {
        for (pRepo = pReposAll; pRepo; pRepo = pRepo->pNext) {
            if (strcmp(pRepo->pszId, CMDLINE_REPO_NAME) == 0)
                continue;
            for (cn_repo = pTdnf->pArgs->cn_repoopts->first_child;
                 cn_repo; cn_repo = cn_repo->next) {
                if (!TDNFIsGlob(cn_repo->name))
                    continue;
                if (fnmatch(cn_repo->name, pRepo->pszId, 0) == 0) {
                    dwError = TDNFRepoConfigFromCnfTree(pTdnf, pRepo, cn_repo);
                    BAIL_ON_TDNF_ERROR(dwError);
                }
            }
        }
        for (pRepo = pReposAll; pRepo; pRepo = pRepo->pNext) {
            for (cn_repo = pTdnf->pArgs->cn_repoopts->first_child;
                 cn_repo; cn_repo = cn_repo->next) {
                struct cnfnode *cn_key;
                if (TDNFIsGlob(cn_repo->name))
                    continue;
                if (strcmp(cn_repo->name, pRepo->pszId) != 0)
                    continue;
                for (cn_key = cn_repo->first_child; cn_key; cn_key = cn_key->next) {
                    if (strcmp(cn_key->name, TDNF_REPO_KEY_BASEURL) == 0)
                        TDNF_SAFE_FREE_STRINGARRAY(pRepo->ppszBaseUrls);
                    else if (strcmp(cn_key->name, TDNF_REPO_KEY_GPGKEY) == 0)
                        TDNF_SAFE_FREE_STRINGARRAY(pRepo->ppszUrlGPGKeys);
                }
                dwError = TDNFRepoConfigFromCnfTree(pTdnf, pRepo, cn_repo);
                BAIL_ON_TDNF_ERROR(dwError);
            }
        }
    }

    *ppReposAll = pReposAll;
cleanup:
    if (ppDirEntries)
    {
        for (nDirIndex = 0; nDirIndex < nDirEntries; nDirIndex++)
        {
            free(ppDirEntries[nDirIndex]);
        }
        free(ppDirEntries);
    }
    TDNF_SAFE_FREE_MEMORY(pszRepoFilePath);
    TDNF_SAFE_FREE_STRINGARRAY(ppszUrlIdTuple);

    return dwError;
error:
    if(ppReposAll)
    {
        *ppReposAll = NULL;
    }
    if(pReposAll)
    {
        TDNFFreeReposInternal(pReposAll);
    }
    goto cleanup;
}

static
uint32_t
TDNFCreateCmdLineRepo(
    PTDNF pTdnf,
    PTDNF_REPO_DATA* ppRepo
    )
{
    uint32_t dwError;
    PTDNF_REPO_DATA pRepo = NULL;

    if(!ppRepo)
    {
        dwError = ERROR_TDNF_INVALID_PARAMETER;
        BAIL_ON_TDNF_ERROR(dwError);
    }

    dwError = TDNFCreateRepo(pTdnf, &pRepo, CMDLINE_REPO_NAME);
    BAIL_ON_TDNF_ERROR(dwError);
    pRepo->nHasMetaData = 0;
    if (pTdnf->pConf->nCliGPGCheck == 0)
        pRepo->nGPGCheck = 0;

    dwError = TDNFSafeAllocateString(CMDLINE_REPO_NAME, &pRepo->pszName);
    BAIL_ON_TDNF_ERROR(dwError);

    *ppRepo = pRepo;
cleanup:
    return dwError;
error:
    if(pRepo)
    {
        TDNFFreeReposInternal(pRepo);
    }
    goto cleanup;
}

static
uint32_t
TDNFCreateRepoFromDirectory(
    PTDNF pTdnf,
    PTDNF_REPO_DATA* ppRepo,
    const char *pszId,
    const char *pszPath
    )
{
    uint32_t dwError = 0;
    PTDNF_REPO_DATA pRepo = NULL;
    int nIsDir = 0;

    if(!ppRepo || !pszId || !pszPath)
    {
        dwError = ERROR_TDNF_INVALID_PARAMETER;
        BAIL_ON_TDNF_ERROR(dwError);
    }

    dwError = TDNFCreateRepo(pTdnf, &pRepo, pszId);
    BAIL_ON_TDNF_ERROR(dwError);
    pRepo->nHasMetaData = 0;

    /* we want it enabled, or there was no point in adding it */
    pRepo->nEnabled = 1;

    dwError = TDNFSafeAllocateString(pszId, &pRepo->pszName);
    BAIL_ON_TDNF_ERROR(dwError);

    dwError = TDNFIsDir(pszPath, &nIsDir);
    if (dwError) {
        pr_err("CreateRepoFromDir: Error while operating on '%s', '%s'\n",
                pszPath, strerror(errno));
    }
    BAIL_ON_TDNF_ERROR(dwError);

    if (!nIsDir)
    {
        pr_err("%s is not a directory\n", pszPath);
        dwError = ERROR_TDNF_INVALID_PARAMETER;
        BAIL_ON_TDNF_ERROR(dwError);
    }

    dwError = TDNFAllocateMemory(sizeof(char **), 2, (void **)&pRepo->ppszBaseUrls);
    BAIL_ON_TDNF_ERROR(dwError);

    dwError = TDNFSafeAllocateString(pszPath, &pRepo->ppszBaseUrls[0]);
    BAIL_ON_TDNF_ERROR(dwError);

    *ppRepo = pRepo;
cleanup:
    return dwError;
error:
    if(ppRepo)
    {
        *ppRepo = NULL;
    }
    if(pRepo)
    {
        TDNFFreeReposInternal(pRepo);
    }
    goto cleanup;
}

static
uint32_t
TDNFCreateRepoFromPath(
    PTDNF pTdnf,
    PTDNF_REPO_DATA* ppRepo,
    const char *pszId,
    const char *pszPath
    )
{
    uint32_t dwError = 0;
    PTDNF_REPO_DATA pRepo = NULL;
    int nIsDir = 0;
    int nDummy = 0;

    if(!ppRepo || !pszId || !pszPath)
    {
        dwError = ERROR_TDNF_INVALID_PARAMETER;
        BAIL_ON_TDNF_ERROR(dwError);
    }

    dwError = TDNFCreateRepo(pTdnf, &pRepo, pszId);
    BAIL_ON_TDNF_ERROR(dwError);

    /* we want it enabled, or there was no point in adding it */
    pRepo->nEnabled = 1;

    dwError = TDNFSafeAllocateString(pszId, &pRepo->pszName);
    BAIL_ON_TDNF_ERROR(dwError);

    dwError = TDNFAllocateMemory(sizeof(char **), 2, (void **)&pRepo->ppszBaseUrls);
    BAIL_ON_TDNF_ERROR(dwError);

    /* '/some/dir' => 'file:///some/dir */
    if (pszPath[0] == '/')
    {
        dwError = TDNFIsDir(pszPath, &nIsDir);
        if (dwError) {
            pr_err("CreateRepoFromPath: Error while operating on '%s', '%s'\n",
                    pszPath, strerror(errno));
        }
        BAIL_ON_TDNF_ERROR(dwError);

        if (nIsDir)
        {
            dwError = TDNFAllocateStringPrintf(&pRepo->ppszBaseUrls[0], "file://%s", pszPath);
            BAIL_ON_TDNF_ERROR(dwError);
        }
    }
    else
    {
        /* valid prefixes including file:// will not return an error */
        dwError = TDNFUriIsRemote(pszPath, &nDummy);
        BAIL_ON_TDNF_ERROR(dwError);

        dwError = TDNFSafeAllocateString(pszPath, &pRepo->ppszBaseUrls[0]);
        BAIL_ON_TDNF_ERROR(dwError);
    }
    *ppRepo = pRepo;
cleanup:
    return dwError;
error:
    if(ppRepo)
    {
        *ppRepo = NULL;
    }
    if(pRepo)
    {
        TDNFFreeReposInternal(pRepo);
    }
    goto cleanup;
}

static
uint32_t
TDNFCreateRepo(
    PTDNF pTdnf,
    PTDNF_REPO_DATA* ppRepo,
    const char *pszId
    )
{
    uint32_t dwError = 0;
    PTDNF_REPO_DATA pRepo = NULL;

    if(!pTdnf || !pTdnf->pArgs || !pTdnf->pConf || !ppRepo || !pszId)
    {
        dwError = ERROR_TDNF_INVALID_PARAMETER;
        BAIL_ON_TDNF_ERROR(dwError);
    }

    if (!TDNFStrIsValidRepoName(pszId))
    {
        pr_err("invalid repo id: %s\n", pszId);
        dwError = ERROR_TDNF_INVALID_PARAMETER;
        BAIL_ON_TDNF_ERROR(dwError);
    }

    dwError = TDNFAllocateMemory(
                  1,
                  sizeof(TDNF_REPO_DATA),
                  (void**)&pRepo);
    BAIL_ON_TDNF_ERROR(dwError);

    dwError = TDNFSafeAllocateString(pszId, &pRepo->pszId);
    BAIL_ON_TDNF_ERROR(dwError);

    pRepo->nEnabled = TDNF_REPO_DEFAULT_ENABLED;
    pRepo->nHasMetaData = 1;
    pRepo->nSkipIfUnavailable = TDNF_REPO_DEFAULT_SKIP;
    pRepo->nGPGCheck = pTdnf->pConf->nGPGCheck;
    pRepo->nSSLVerify = pTdnf->pConf->nSSLVerify;
    if (pTdnf->pConf->pszSSLCaCert)
    {
        dwError = TDNFSafeAllocateString(pTdnf->pConf->pszSSLCaCert, &pRepo->pszSSLCaCert);
        BAIL_ON_TDNF_ERROR(dwError);
    }
    if (pTdnf->pConf->pszSSLClientCert)
    {
        dwError = TDNFSafeAllocateString(pTdnf->pConf->pszSSLClientCert, &pRepo->pszSSLClientCert);
        BAIL_ON_TDNF_ERROR(dwError);
    }
    if (pTdnf->pConf->pszSSLClientKey)
    {
        dwError = TDNFSafeAllocateString(pTdnf->pConf->pszSSLClientKey, &pRepo->pszSSLClientKey);
        BAIL_ON_TDNF_ERROR(dwError);
    }
    pRepo->lMetadataExpire = TDNF_REPO_DEFAULT_METADATA_EXPIRE;
    pRepo->nPriority = TDNF_REPO_DEFAULT_PRIORITY;
    pRepo->nTimeout = TDNF_REPO_DEFAULT_TIMEOUT;
    pRepo->nMinrate = TDNF_REPO_DEFAULT_MINRATE;
    pRepo->nThrottle = TDNF_REPO_DEFAULT_THROTTLE;
    pRepo->nRetries = TDNF_REPO_DEFAULT_RETRIES;
    pRepo->nSkipMDFileLists = TDNF_REPO_DEFAULT_SKIP_MD_FILELISTS;
    pRepo->nSkipMDUpdateInfo = TDNF_REPO_DEFAULT_SKIP_MD_UPDATEINFO;
    pRepo->nSkipMDOther = TDNF_REPO_DEFAULT_SKIP_MD_OTHER;

    *ppRepo = pRepo;
cleanup:
    return dwError;
error:
    if(ppRepo)
    {
        *ppRepo = NULL;
    }
    if(pRepo)
    {
        TDNFFreeReposInternal(pRepo);
    }
    goto cleanup;
}

static uint32_t
TDNFEventRepoReadConfigEnd(
    PTDNF pTdnf,
    const struct cnfnode *cn_section
    )
{
    uint32_t dwError = 0;
    TDNF_EVENT_CONTEXT stContext = {0};

    if (!pTdnf || !cn_section)
    {
        dwError = ERROR_TDNF_INVALID_PARAMETER;
        BAIL_ON_TDNF_ERROR(dwError);
    }

    stContext.nEvent = MAKE_PLUGIN_EVENT(
                           TDNF_PLUGIN_EVENT_TYPE_REPO,
                           TDNF_PLUGIN_EVENT_STATE_READCONFIG,
                           TDNF_PLUGIN_EVENT_PHASE_END);
    dwError = TDNFAddEventDataPtr(&stContext,
                  TDNF_EVENT_ITEM_REPO_SECTION,
                  cn_section);
    BAIL_ON_TDNF_ERROR(dwError);

    dwError = TDNFPluginRaiseEvent(pTdnf, &stContext);
    BAIL_ON_TDNF_ERROR(dwError);

cleanup:
    TDNFFreeEventData(stContext.pData);
    return dwError;
error:
    goto cleanup;
}

static uint32_t
TDNFEventRepoReadConfigStart(
    PTDNF pTdnf,
    const struct cnfnode *cn_section
    )
{
    uint32_t dwError = 0;
    TDNF_EVENT_CONTEXT stContext = {0};

    if (!pTdnf || !cn_section)
    {
        dwError = ERROR_TDNF_INVALID_PARAMETER;
        BAIL_ON_TDNF_ERROR(dwError);
    }

    stContext.nEvent = MAKE_PLUGIN_EVENT(
                           TDNF_PLUGIN_EVENT_TYPE_REPO,
                           TDNF_PLUGIN_EVENT_STATE_READCONFIG,
                           TDNF_PLUGIN_EVENT_PHASE_START);
    dwError = TDNFAddEventDataPtr(&stContext,
                  TDNF_EVENT_ITEM_REPO_SECTION,
                  cn_section);
    BAIL_ON_TDNF_ERROR(dwError);

    dwError = TDNFPluginRaiseEvent(pTdnf, &stContext);
    BAIL_ON_TDNF_ERROR(dwError);

cleanup:
    TDNFFreeEventData(stContext.pData);
    return dwError;
error:
    goto cleanup;
}

uint32_t
TDNFLoadReposFromFile(
    PTDNF pTdnf,
    const char* pszRepoFile,
    PTDNF_REPO_DATA* ppRepos
    )
{
    uint32_t dwError = 0;
    char *pszMetadataExpire = NULL;

    PTDNF_REPO_DATA pRepos = NULL;
    PTDNF_REPO_DATA pRepo = NULL;

    struct cnfnode *cn_conf = NULL, *cn_section;
    struct cnfmodule *mod_ini;

    mod_ini = find_cnfmodule("ini");
    if (mod_ini == NULL) {
        dwError = ERROR_TDNF_INVALID_PARAMETER;
        BAIL_ON_TDNF_ERROR(dwError);
    }

    cn_conf = cnfmodule_parse_file(mod_ini, pszRepoFile);
    if (cn_conf == NULL)
    {
        if (errno != 0)
        {
            dwError = errno;
            BAIL_ON_TDNF_SYSTEM_ERROR(dwError);
        }
        else
        {
            dwError = ERROR_TDNF_CONF_FILE_LOAD;
            BAIL_ON_TDNF_ERROR(dwError);
        }
    }

    /* cn_conf == NULL => we will not reach here */
    /* coverity[var_deref_op] */
    for(cn_section = cn_conf->first_child; cn_section; cn_section = cn_section->next)
    {
        if (cn_section->name[0] == '.')
            continue;

        dwError = TDNFCreateRepo(pTdnf, &pRepo, cn_section->name);
        BAIL_ON_TDNF_ERROR(dwError);

        /* plugin event repo readconfig start */
        dwError = TDNFEventRepoReadConfigStart(pTdnf, cn_section);
        BAIL_ON_TDNF_ERROR(dwError);

        dwError = TDNFRepoConfigFromCnfTree(pTdnf, pRepo, cn_section);
        BAIL_ON_TDNF_ERROR(dwError);

        /* plugin event repo readconfig end */
        dwError = TDNFEventRepoReadConfigEnd(pTdnf, cn_section);
        BAIL_ON_TDNF_ERROR(dwError);

        /* default to repo id if name isn't set */
        if (pRepo->pszName == NULL)
            SET_STRING(pRepo->pszName, pRepo->pszId);

        /* override from cmd line */
        if (pTdnf->pArgs->nNoGPGCheck) {
            pRepo->nGPGCheck = 0;
        }

        pRepo->pNext = pRepos;
        pRepos = pRepo;
        pRepo = NULL;
    }

    *ppRepos = pRepos;

cleanup:
    destroy_cnftree(cn_conf);
    TDNF_SAFE_FREE_MEMORY(pszMetadataExpire);
    return dwError;

error:
    if(ppRepos)
    {
        *ppRepos = NULL;
    }
    TDNFFreeRepos(pRepo);
    if(pRepos)
    {
        TDNFFreeReposInternal(pRepos);
    }
    goto cleanup;
}

uint32_t
TDNFRepoListFinalize(
    PTDNF pTdnf
    )
{
    uint32_t dwError = 0;
    struct cnfnode *cn = NULL;
    PTDNF_REPO_DATA pRepo = NULL;
    int nRepoidSeen = 0;

    if(!pTdnf || !pTdnf->pArgs || !pTdnf->pRepos)
    {
        dwError = ERROR_TDNF_INVALID_PARAMETER;
        BAIL_ON_TDNF_ERROR(dwError);
    }

    /* There could be overrides to enable/disable
       repo such as cmdline args, api overrides */
    for (cn = pTdnf->pArgs->cn_setopts->first_child; cn; cn = cn->next) {
        int isEnabled = -1;
        char **ppszRepos = NULL;

        if (!strcmp(cn->name, "enablerepo"))
            isEnabled = 1;
        else if (!strcmp(cn->name, "disablerepo"))
            isEnabled = 0;

        if (isEnabled != -1) {
            dwError = TDNFSplitStringToArray(cn->value, ",", &ppszRepos);
            BAIL_ON_TDNF_ERROR(dwError);

            for (int i = 0; ppszRepos[i]; ++i) {
              dwError = TDNFAlterRepoState(pTdnf->pRepos, isEnabled, ppszRepos[i]);
              BAIL_ON_TDNF_ERROR(dwError);
            }

            TDNF_SAFE_FREE_STRINGARRAY(ppszRepos);
        } else if (!strcmp(cn->name, "repo") || !strcmp(cn->name, "repoid")) {
            if (!nRepoidSeen) {
              dwError = TDNFAlterRepoState(pTdnf->pRepos, 0, "*");
              BAIL_ON_TDNF_ERROR(dwError);
              nRepoidSeen = 1;
            }

            ppszRepos = NULL;
            dwError = TDNFSplitStringToArray(cn->value, ",", &ppszRepos);
            BAIL_ON_TDNF_ERROR(dwError);

            for (int i = 0; ppszRepos[i]; ++i) {
              dwError = TDNFAlterRepoState(pTdnf->pRepos, 1, ppszRepos[i]);
              BAIL_ON_TDNF_ERROR(dwError);
            }

            TDNF_SAFE_FREE_STRINGARRAY(ppszRepos);
        }
    }

    /* Now that the overrides are applied, replace config vars
       for all repos. */
    for(pRepo = pTdnf->pRepos; pRepo; pRepo = pRepo->pNext)
    {
        if(pRepo->pszName)
        {
            dwError = TDNFConfigReplaceVars(pTdnf, &pRepo->pszName);
            BAIL_ON_TDNF_ERROR(dwError);
        }
        if(pRepo->ppszBaseUrls)
        {
            for (int i = 0; pRepo->ppszBaseUrls[i]; i++)
            {
                dwError = TDNFConfigReplaceVars(pTdnf, &(pRepo->ppszBaseUrls[i]));
                BAIL_ON_TDNF_ERROR(dwError);
            }
        }
        if(pRepo->pszMetaLink)
        {
            dwError = TDNFConfigReplaceVars(pTdnf, &pRepo->pszMetaLink);
            BAIL_ON_TDNF_ERROR(dwError);
        }
        if(pRepo->pszMirrorList)
        {
            dwError = TDNFConfigReplaceVars(pTdnf, &pRepo->pszMirrorList);
            BAIL_ON_TDNF_ERROR(dwError);
        }
        if(!IsNullOrEmptyString(pRepo->pszSnapshotUrl))
        {
            dwError = TDNFConfigReplaceVars(pTdnf, &pRepo->pszSnapshotUrl);
            BAIL_ON_TDNF_ERROR(dwError);
        }
        if (pRepo->ppszUrlGPGKeys)
        {
            for (int i = 0; pRepo->ppszUrlGPGKeys[i]; i++)
            {
                dwError = TDNFConfigReplaceVars(pTdnf, &(pRepo->ppszUrlGPGKeys[i]));
                BAIL_ON_TDNF_ERROR(dwError);
            }
        }
        if(pRepo->pszUser)
        {
            dwError = TDNFConfigReplaceVars(pTdnf, &pRepo->pszUser);
            BAIL_ON_TDNF_ERROR(dwError);
        }
        if(pRepo->pszPass)
        {
            dwError = TDNFConfigReplaceVars(pTdnf, &pRepo->pszPass);
            BAIL_ON_TDNF_ERROR(dwError);
        }

        if (pRepo->pszMetaLink)
        {
            dwError = SolvCreateRepoCacheName(pRepo->pszId,
                                              pRepo->pszMetaLink,
                                              &pRepo->pszCacheName);
        }
        else if (pRepo->pszMirrorList)
        {
            dwError = SolvCreateRepoCacheName(pRepo->pszId,
                                              pRepo->pszMirrorList,
                                              &pRepo->pszCacheName);
        }
        else if (pRepo->ppszBaseUrls && pRepo->ppszBaseUrls[0])
        {
            dwError = SolvCreateRepoCacheName(pRepo->pszId,
                                              pRepo->ppszBaseUrls[0],
                                              &pRepo->pszCacheName);
        }
        BAIL_ON_TDNF_ERROR(dwError);
    }
cleanup:
    return dwError;
error:
    goto cleanup;
}

uint32_t
TDNFAlterRepoState(
    PTDNF_REPO_DATA pRepos,
    int nEnable,
    const char* pszId
    )
{
    uint32_t dwError = 0;
    int nIsGlob = 0;
    if(!pRepos || IsNullOrEmptyString(pszId))
    {
        dwError = ERROR_TDNF_INVALID_PARAMETER;
        BAIL_ON_TDNF_ERROR(dwError);
    }

    nIsGlob = TDNFIsGlob(pszId);

    for (; pRepos; pRepos = pRepos->pNext)
    {
        bool nMatch = false;

        if(nIsGlob)
        {
            if(!fnmatch(pszId, pRepos->pszId, 0))
            {
                nMatch = true;
            }
        }
        else if(!strcmp(pRepos->pszId, pszId))
        {
            nMatch = true;
        }
        if(nMatch)
        {
            pRepos->nEnabled = nEnable;
            if(!nIsGlob)
            {
                break;
            }
        }
    }
cleanup:
    return dwError;

error:
    goto cleanup;
}

uint32_t
TDNFCloneRepo(
    PTDNF_REPO_DATA pRepoIn,
    PTDNF_REPO_DATA* ppRepo
    )
{
    uint32_t dwError = 0;
    PTDNF_REPO_DATA pRepo = NULL;

    if(!pRepoIn || !ppRepo)
    {
        dwError = ERROR_TDNF_INVALID_PARAMETER;
        BAIL_ON_TDNF_ERROR(dwError);
    }

    dwError = TDNFAllocateMemory(1, sizeof(TDNF_REPO_DATA), (void**)&pRepo);
    BAIL_ON_TDNF_ERROR(dwError);

    /* cli needs just nEnabled, pszId, pszName */
    pRepo->nEnabled = pRepoIn->nEnabled;

    dwError = TDNFSafeAllocateString(pRepoIn->pszId, &pRepo->pszId);
    BAIL_ON_TDNF_ERROR(dwError);

    dwError = TDNFSafeAllocateString(pRepoIn->pszName, &pRepo->pszName);
    BAIL_ON_TDNF_ERROR(dwError);

    /* python needs also pszBaseUrl and pszMetaLink */
    if (pRepoIn->ppszBaseUrls && pRepoIn->ppszBaseUrls[0]) {
        dwError = TDNFAllocateStringArray(pRepoIn->ppszBaseUrls, &pRepo->ppszBaseUrls);
        BAIL_ON_TDNF_ERROR(dwError);
    }

    dwError = TDNFSafeAllocateString(
                  pRepoIn->pszMetaLink,
                  &pRepo->pszMetaLink);
    BAIL_ON_TDNF_ERROR(dwError);

    *ppRepo = pRepo;

cleanup:
    return dwError;

error:
    if(ppRepo)
    {
        *ppRepo = NULL;
    }
    if(pRepo)
    {
        TDNFFreeRepos(pRepo);
    }
    goto cleanup;
}

void
TDNFFreeReposInternal(
    PTDNF_REPO_DATA pRepos
    )
{
    PTDNF_REPO_DATA pRepo = NULL;
    while(pRepos)
    {
        pRepo = pRepos;
        TDNF_SAFE_FREE_MEMORY(pRepo->pszId);
        TDNF_SAFE_FREE_MEMORY(pRepo->pszName);
        TDNF_SAFE_FREE_STRINGARRAY(pRepo->ppszBaseUrls);
        TDNF_SAFE_FREE_MEMORY(pRepo->pszMetaLink);
        TDNF_SAFE_FREE_MEMORY(pRepo->pszMirrorList);
        TDNF_SAFE_FREE_MEMORY(pRepo->pszSnapshotUrl);
        TDNF_SAFE_FREE_MEMORY(pRepo->pszSnapshotFile);
        TDNF_SAFE_FREE_MEMORY(pRepo->pszSSLCaCert);
        TDNF_SAFE_FREE_MEMORY(pRepo->pszSSLClientCert);
        TDNF_SAFE_FREE_MEMORY(pRepo->pszSSLClientKey);
        TDNF_SAFE_FREE_STRINGARRAY(pRepo->ppszUrlGPGKeys);
        TDNF_SAFE_FREE_MEMORY(pRepo->pszUser);
        TDNF_SAFE_FREE_MEMORY(pRepo->pszPass);
        TDNF_SAFE_FREE_MEMORY(pRepo->pszCacheName);
        pRepos = pRepo->pNext;
        TDNF_SAFE_FREE_MEMORY(pRepo);
    }
}
