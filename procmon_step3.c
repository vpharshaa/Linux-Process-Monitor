#include <stdio.h>
#include <stdlib.h>
#include <dirent.h>
#include <string.h>
#include <unistd.h>
#include <signal.h>

typedef struct {
    int pid;
    char name[256];
    long rss_kb;
    double cpu;
} procinfo_t;

// --- Forward declarations ---
long get_total_mem_kb();
long get_proc_rss_kb(int pid);
unsigned long long read_total_jiffies();
unsigned long long get_proc_jiffies(int pid);
void read_proc_name(int pid,char *out,size_t n);
int collect_processes(procinfo_t **arr,size_t *count);
void calculate_cpu(procinfo_t *plist,size_t n);
void show_processes(procinfo_t *plist,size_t n,long mem_total);
void kill_process(int pid);

// --- Main interactive menu ---
int main() {
    procinfo_t *plist=NULL; size_t n=0;
    long mem_total=get_total_mem_kb();
    char choice[16];

    while(1){
        if(collect_processes(&plist,&n)!=0){printf("Failed\n"); break;}
        calculate_cpu(plist,n);
        show_processes(plist,n,mem_total);

        printf("\nOptions:\n1. Search by PID\n2. Search by Name\n3. Kill PID\n4. Refresh\n5. Exit\nChoose: ");
        if(!fgets(choice,sizeof(choice),stdin)) break;

        int opt=atoi(choice);
        if(opt==1){
            printf("Enter PID: ");
            int pid; scanf("%d",&pid); getchar();
            for(size_t i=0;i<n;i++)
                if(plist[i].pid==pid)
                    printf("PID:%d Name:%s CPU:%.2f%% Mem:%.2f%%\n",plist[i].pid,plist[i].name,plist[i].cpu,(double)plist[i].rss_kb/mem_total*100);
        } else if(opt==2){
            printf("Enter Name: ");
            char name[256]; scanf("%s",name); getchar();
            for(size_t i=0;i<n;i++)
                if(strstr(plist[i].name,name))
                    printf("PID:%d Name:%s CPU:%.2f%% Mem:%.2f%%\n",plist[i].pid,plist[i].name,plist[i].cpu,(double)plist[i].rss_kb/mem_total*100);
        } else if(opt==3){
            printf("Enter PID to kill: "); int pid; scanf("%d",&pid); getchar();
            kill_process(pid);
        } else if(opt==5){
            break;
        }
        printf("\nPress Enter to continue...");
        getchar();
    }

    free(plist);
    return 0;
}

// --- Functions ---
void kill_process(int pid){
    if(kill(pid,SIGTERM)==0)
        printf("Process %d terminated successfully.\n",pid);
    else
        perror("Kill failed");
}

void show_processes(procinfo_t *plist,size_t n,long mem_total){
    printf("\n%-8s %-25s %-6s %-6s\n","PID","Name","CPU%","Mem%");
    for(size_t i=0;i<n;i++){
        double memp=(mem_total>0)?100.0*(double)plist[i].rss_kb/(double)mem_total:0;
        printf("%-8d %-25s %-6.2f %-6.2f\n",plist[i].pid,plist[i].name,plist[i].cpu,memp);
    }
}

// --- Previous Step 2 helper functions ---
long get_total_mem_kb() {
    FILE *f = fopen("/proc/meminfo","r");
    if (!f) return 0;
    char key[64]; long val;
    while (fscanf(f,"%63s %ld kB\n", key, &val) == 2) {
        if (strcmp(key,"MemTotal:")==0) { fclose(f); return val; }
    }
    fclose(f); return 0;
}

long get_proc_rss_kb(int pid) {
    char path[64], line[256];
    snprintf(path,sizeof(path),"/proc/%d/status", pid);
    FILE *f = fopen(path,"r"); if (!f) return 0;
    while (fgets(line,sizeof(line),f)) {
        if (strncmp(line,"VmRSS:",6)==0) {
            long kb=0; sscanf(line+6,"%ld",&kb); fclose(f); return kb;
        }
    }
    fclose(f); return 0;
}

unsigned long long read_total_jiffies() {
    FILE *f=fopen("/proc/stat","r"); if(!f) return 0;
    char buf[1024]; if(!fgets(buf,sizeof(buf),f)){fclose(f);return 0;} fclose(f);
    char *p=buf; while(*p && !(*p>='0' && *p<='9')) p++;
    unsigned long long sum=0,val;
    while(*p && sscanf(p,"%llu",&val)==1){
        sum+=val;
        while(*p && *p!=' ' && *p!='\n') p++; while(*p==' ') p++;
    }
    return sum;
}

unsigned long long get_proc_jiffies(int pid) {
    char path[64], buf[1024]; snprintf(path,sizeof(path),"/proc/%d/stat", pid);
    FILE *f=fopen(path,"r"); if(!f) return 0; if(!fgets(buf,sizeof(buf),f)){fclose(f);return 0;} fclose(f);
    char *s=buf; while(*s && *s!=' ') s++; while(*s==' ') s++;
    if(*s=='('){while(*s && *s!=')') s++; if(*s==')') s++;} 
    int field=3; unsigned long long utime=0,stime=0;
    while(*s && field<=15){
        while(*s==' ') s++;
        char token[64]; int i=0;
        while(*s && *s!=' ' && *s!='\n'){if(i<63) token[i++]=*s;s++;}
        token[i]=0;
        if(field==14) utime=strtoull(token,NULL,10);
        if(field==15) stime=strtoull(token,NULL,10);
        field++;
    }
    return utime+stime;
}

void read_proc_name(int pid,char *out,size_t n){
    char path[64]; snprintf(path,sizeof(path),"/proc/%d/comm",pid);
    FILE *f=fopen(path,"r"); if(f){ if(fgets(out,n,f)) out[strcspn(out,"\n")]=0; else out[0]=0; fclose(f);} else out[0]=0;
}

int collect_processes(procinfo_t **arr,size_t *count){
    DIR *dr=opendir("/proc"); if(!dr){perror("open /proc");return -1;}
    struct dirent *de; size_t cap=256; *arr=malloc(cap*sizeof(procinfo_t)); *count=0;
    while((de=readdir(dr))!=NULL){
        int pid=atoi(de->d_name); if(pid<=0) continue;
        if(*count>=cap){cap*=2; *arr=realloc(*arr,cap*sizeof(procinfo_t));}
        procinfo_t *p=&(*arr)[*count]; p->pid=pid; read_proc_name(pid,p->name,sizeof(p->name));
        p->rss_kb=get_proc_rss_kb(pid); p->cpu=0; (*count)++;
    }
    closedir(dr); return 0;
}

void calculate_cpu(procinfo_t *plist,size_t n){
    unsigned long long total1=read_total_jiffies();
    unsigned long long proc1[n]; for(size_t i=0;i<n;i++) proc1[i]=get_proc_jiffies(plist[i].pid);
    sleep(1);
    unsigned long long total2=read_total_jiffies();
    for(size_t i=0;i<n;i++){
        unsigned long long proc2=get_proc_jiffies(plist[i].pid);
        unsigned long long dproc=(proc2>proc1[i])?(proc2-proc1[i]):0;
        unsigned long long dtotal=(total2>total1)?(total2-total1):1;
        plist[i].cpu=100.0*(double)dproc/(double)dtotal;
    }
}
