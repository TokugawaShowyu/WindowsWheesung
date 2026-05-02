#include <windows.h>
#include <stdio.h>
#include <tlhelp32.h>
#include <psapi.h>
#include <aclapi.h>
#include <sddl.h>
#include <stdlib.h>
#include <wincon.h>
#include <conio.h>

ULARGE_INTEGER  lastCPU, lastSysCPU, lastUserCPU;
int numProcessors;

struct ProcessInfo
{
	DWORD pid;
	char name[MAX_PATH];
	double cpuPercent;
	double memMB;
	DWORD integrityLevel;
	DWORD threadCount;
	DWORD handleCount;
};

DWORD GetProcessIntegrityLevel(HANDLE hProcess)
{
	HANDLE hToken = NULL;
	DWORD dwIntegrityLevel = 0;

	if (OpenProcessToken(hProcess, TOKEN_QUERY, &hToken))
	{
		DWORD dwLength = 0;
		GetTokenInformation(hToken, TokenIntegrityLevel, NULL, 0, &dwLength);

		if (dwLength)
		{
			PTOKEN_MANDATORY_LABEL pTIL = (PTOKEN_MANDATORY_LABEL)malloc(dwLength);
			if (pTIL)
			{
				if (GetTokenInformation(hToken, TokenIntegrityLevel, pTIL, dwLength, &dwLength))
				{
					dwIntegrityLevel = *GetSidSubAuthority(pTIL->Label.Sid,
						(DWORD)(*GetSidSubAuthorityCount(pTIL->Label.Sid) - 1));
				}
				free(pTIL);
            }
		}
		CloseHandle(hToken);
	}
	return dwIntegrityLevel;
}

const char* IntegrityLevelToString(DWORD level)
{
	if (level >= 0x4000) return "系统";
	if (level >= 0x3000) return "高";
	if (level >= 0x2000) return "中";
	if (level >= 0x1000) return "低";
	return "未知";
}

ProcessInfo processes[1024];

int sortByCPU = 1;

int filterLevel = 0;

const char* filterNames[] = { "全部", "系统", "高", "中", "低" };

DWORD GetThreadCount(DWORD pid)
{
	HANDLE hSnapshot = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0);
	if (hSnapshot == INVALID_HANDLE_VALUE) return 0;

	THREADENTRY32 te;
	te.dwSize = sizeof(THREADENTRY32);
	DWORD count = 0;

	if (Thread32First(hSnapshot, &te))
	{
		do
		{
			if (te.th32OwnerProcessID == pid) count++;
		} while (Thread32Next(hSnapshot, &te));
	}

	CloseHandle(hSnapshot);
	return count;
}

int main()
{   
	HANDLE hConsole = GetStdHandle(STD_OUTPUT_HANDLE);
	system("cls");
    printf("\n\n\n");
	SetConsoleTextAttribute(hConsole, 15);
	printf("██╗    ██╗██╗███╗   ██╗██████╗  ██████╗ ██╗    ██╗███████╗    ██╗  ██╗███████╗███████╗██╗   ██╗███╗   ██╗ ██████╗ \n");
	printf("██║    ██║██║████╗  ██║██╔══██╗██╔═══██╗██║    ██║██╔════╝    ██║  ██║██╔════╝██╔════╝██║   ██║████╗  ██║██╔════╝ \n");

	SetConsoleTextAttribute(hConsole, 13);
	printf("██║ █╗ ██║██║██╔██╗ ██║██║  ██║██║   ██║██║ █╗ ██║███████╗    ███████║█████╗  ███████╗██║   ██║██╔██╗ ██║██║  ███╗\n");
	printf("██║███╗██║██║██║╚██╗██║██║  ██║██║   ██║██║███╗██║╚════██║    ██╔══██║██╔══╝  ╚════██║██║   ██║██║╚██╗██║██║   ██║\n");

	SetConsoleTextAttribute(hConsole, 15);
	printf("╚███╔███╔╝██║██║ ╚████║██████╔╝╚██████╔╝╚███╔███╔╝███████║    ██║  ██║███████╗███████║╚██████╔╝██║ ╚████║╚██████╔╝\n");
	printf(" ╚══╝╚══╝ ╚═╝╚═╝  ╚═══╝╚═════╝  ╚═════╝  ╚══╝╚══╝ ╚══════╝    ╚═╝  ╚═╝╚══════╝╚══════╝ ╚═════╝ ╚═╝  ╚═══╝ ╚═════╝ \n");

	SetConsoleTextAttribute(hConsole, 7);
	printf("\n\n");

	int total = 50;  
	for (int i = 0; i <= total; i++)
	{
		printf("\r[");
		for (int j = 0; j < total; j++)
		{
			if (j < i) printf("\xDB");
			else printf("\xB0");
		}
		printf("] %d%%", (i * 100 / total));

		fflush(stdout);  
		Sleep(30);       
	}

	printf("\n\n按任意键继续...");
	_getch();

	system("cls");
	
	SYSTEM_INFO sysInfo;
	GetSystemInfo(&sysInfo);
	numProcessors = sysInfo.dwNumberOfProcessors;

	while (1)
	{
		if (_kbhit())
		{
			char ch = _getch();
			switch (ch)
			{
			case '1': sortByCPU = 1; break;
			case '2': sortByCPU = 0; break;
			case '3': filterLevel = 0; break;
			case '4': filterLevel = 1; break;
			case '5': filterLevel = 2; break;
			case '6': filterLevel = 3; break;
			case '7': filterLevel = 4; break;
			case '0': return 0;
			}
		}

        system("cls");

		printf("WindowsWheesung v1.1 - 实时监控 (%s) 过滤: %s\n",
			sortByCPU ? "按 CPU 排序" : "按内存排序",
			filterNames[filterLevel]);
		printf("【按键】1:CPU排序 2:内存排序 3-7:过滤级别(全/系统/高/中/低) 0:退出\n");
		printf("CPU 核心数：%d\n\n", numProcessors);

		fflush(stdout);
		 
		
		int count = 0;

		FILETIME ftSysIdle, ftSysKernel, ftSysUser;
		GetSystemTimes(&ftSysIdle, &ftSysKernel, &ftSysUser);

		HANDLE hSnapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
		if (hSnapshot == INVALID_HANDLE_VALUE)
		{
			printf("无法获取进程快照\n");
			Sleep(1000);
			continue;
		}

		PROCESSENTRY32 pe;
		pe.dwSize = sizeof(PROCESSENTRY32);

		if (Process32First(hSnapshot, &pe))
		{
			do
			{
				HANDLE hProcess = OpenProcess(PROCESS_QUERY_INFORMATION | PROCESS_VM_READ, FALSE, pe.th32ProcessID);
				if (hProcess)
				{   
					DWORD threadCount = GetThreadCount(pe.th32ProcessID);

					DWORD handleCount = 0;
					GetProcessHandleCount(hProcess, &handleCount);

					DWORD integrity = GetProcessIntegrityLevel(hProcess);
					const char* integrityStr = IntegrityLevelToString(integrity);

					FILETIME ftCreate, ftExit, ftKernel, ftUser;
					GetProcessTimes(hProcess, &ftCreate, &ftExit, &ftKernel, &ftUser);

					ULARGE_INTEGER kernel, user;
					kernel.LowPart = ftKernel.dwLowDateTime;
					kernel.HighPart = ftKernel.dwHighDateTime;
					user.LowPart = ftUser.dwLowDateTime;
					user.HighPart = ftUser.dwHighDateTime;

					ULARGE_INTEGER total;
					total.QuadPart = kernel.QuadPart + user.QuadPart;

					PROCESS_MEMORY_COUNTERS pmc;
					pmc.cb = sizeof(PROCESS_MEMORY_COUNTERS);
					double memMB = 0.0;
					if (GetProcessMemoryInfo(hProcess, &pmc, sizeof(pmc)))
					{
						memMB = pmc.WorkingSetSize / (1024.0 * 1024.0);
					}

					double percent = 0.0;
					if (lastCPU.QuadPart != 0)
					{
						percent = (total.QuadPart - lastCPU.QuadPart) * 100.0 / numProcessors;
					}

					lastCPU = total;

					processes[count].pid = pe.th32ProcessID;
					strcpy_s(processes[count].name, MAX_PATH, pe.szExeFile);
					processes[count].cpuPercent = percent;
					processes[count].memMB = memMB;
					processes[count].integrityLevel = integrity;
					processes[count].threadCount = threadCount;
					processes[count].handleCount = handleCount;
					count++;

					CloseHandle(hProcess);
				}
				else
				{
					printf("PID: %6d %-25s 无法打开进程\n", pe.th32ProcessID, pe.szExeFile);
				}

			} while (Process32Next(hSnapshot, &pe));
		}

		CloseHandle(hSnapshot);

		for (int i = 0; i < count - 1; i++)
		{
			for (int j = 0; j < count - i; j++)
			{
				int needSwap = 0;
				if (sortByCPU)
				{
					needSwap = processes[j].cpuPercent < processes[j + 1].cpuPercent;
				}
				else
				{
					needSwap = processes[j].memMB < processes[j + 1].memMB;
				}

				if (needSwap)
				{
					ProcessInfo temp = processes[j];
					processes[j] = processes[j + 1];
					processes[j + 1] = temp;
				}
			}
		}

		for (int i = 0; i < count; i++)
		{   
			if (filterLevel == 1 && processes[i].integrityLevel < 0x4000) continue;
			if (filterLevel == 2 && processes[i].integrityLevel < 0x3000) continue;
			if (filterLevel == 3 && processes[i].integrityLevel < 0x2000) continue;
			if (filterLevel == 4 && processes[i].integrityLevel < 0x1000) continue;

			int isHigh = 0;
			if (sortByCPU && processes[i].cpuPercent > 10.0)
				isHigh = 1;
			if (!sortByCPU && processes[i].memMB > 500.0)
				isHigh = 1;

			if (isHigh)
				SetConsoleTextAttribute(hConsole, 12);
			else
				SetConsoleTextAttribute(hConsole, 7);

			const char* integrityStr = IntegrityLevelToString(processes[i].integrityLevel);
			printf("PID: %6d %-25s CPU: %6.2f%% MEM: %6.2f MB THR: %4d HDL: %5d IL: %s\n",
				processes[i].pid, processes[i].name,
				processes[i].cpuPercent, processes[i].memMB,
				processes[i].threadCount,processes[i].handleCount, integrityStr);
		}

		SetConsoleTextAttribute(hConsole, 7);

		Sleep(5000);
	}
	return 0;
}