#include <iostream>
#include <string>
#include <sstream>
#include <vector>
#include <algorithm>
#include <cstring>
#include <cstdlib>
#include <winsock2.h>
#include <ws2tcpip.h>
#pragma comment(lib, "ws2_32.lib")
using namespace std;

struct Doctor {
    int id;
    string name, specialization;
    double fee;
    Doctor *left, *right;
    Doctor(int i, string n, string s, double f) {
        id=i; name=n; specialization=s; fee=f; left=right=NULL;
    }
};

struct Patient {
    int id;
    string name, phone, age;
    Patient *next;
    Patient(int i, string n, string p, string a) {
        id=i; name=n; phone=p; age=a; next=NULL;
    }
};

struct Appointment {
    int id, patientId, doctorId;
    string patientName, doctorName, date, status;
    Appointment *prev, *next;
    Appointment(int i, int p, int d, string pn, string dn, string dt) {
        id=i; patientId=p; doctorId=d; patientName=pn; doctorName=dn;
        date=dt; status="Pending"; prev=next=NULL;
    }
};

struct QueueNode {
    int appointmentId;
    QueueNode *next;
    QueueNode(int id) { appointmentId=id; next=NULL; }
};

struct StackNode {
    string record;
    StackNode *next;
    StackNode(string r) { record=r; next=NULL; }
};

class HospitalSystem {
private:
    Patient *patientHead;
    Appointment *appointmentHead, *appointmentTail;
    Doctor *doctorRoot;
    QueueNode *frontNode, *rearNode;
    StackNode *topNode;
    int nextPatient, nextDoctor, nextAppointment;

    Doctor* insertDoctorNode(Doctor *root, Doctor *node) {
        if(root==NULL) return node;
        if(node->id < root->id) root->left=insertDoctorNode(root->left,node);
        else root->right=insertDoctorNode(root->right,node);
        return root;
    }

    void doctorsInOrder(Doctor *root, vector<Doctor*> &items) {
        if(root==NULL) return;
        doctorsInOrder(root->left,items);
        items.push_back(root);
        doctorsInOrder(root->right,items);
    }

    Doctor* findDoctorNode(Doctor *root, int id) {
        if(root==NULL || root->id==id) return root;
        if(id<root->id) return findDoctorNode(root->left,id);
        return findDoctorNode(root->right,id);
    }

    Doctor* minimumDoctor(Doctor *root) {
        while(root && root->left) root=root->left;
        return root;
    }

    Doctor* deleteDoctorNode(Doctor *root, int id) {
        if(root==NULL) return NULL;
        if(id<root->id) root->left=deleteDoctorNode(root->left,id);
        else if(id>root->id) root->right=deleteDoctorNode(root->right,id);
        else {
            if(root->left==NULL) {
                Doctor *temp=root->right; delete root; return temp;
            }
            if(root->right==NULL) {
                Doctor *temp=root->left; delete root; return temp;
            }
            Doctor *temp=minimumDoctor(root->right);
            root->id=temp->id; root->name=temp->name;
            root->specialization=temp->specialization; root->fee=temp->fee;
            root->right=deleteDoctorNode(root->right,temp->id);
        }
        return root;
    }

    string lowerText(string value) {
        for(size_t i=0;i<value.size();i++) value[i]=(char)tolower((unsigned char)value[i]);
        return value;
    }

    string jsonEscape(string value) {
        string out;
        for(size_t i=0;i<value.size();i++) {
            char c=value[i];
            if(c=='"' || c=='\\') { out+='\\'; out+=c; }
            else if(c=='\n') out+="\\n";
            else if(c=='\r') out+="\\r";
            else if(c=='\t') out+="\\t";
            else if((unsigned char)c>=32) out+=c;
        }
        return out;
    }

    string decode(string value) {
        string out;
        for(size_t i=0;i<value.size();i++) {
            if(value[i]=='+') out+=' ';
            else if(value[i]=='%' && i+2<value.size()) {
                string hex=value.substr(i+1,2);
                char c=(char)strtol(hex.c_str(),NULL,16);
                out+=c; i+=2;
            } else out+=value[i];
        }
        return out;
    }

    string getValue(string data, string key) {
        string token=key+"=";
        size_t start=data.find(token);
        if(start==string::npos) return "";
        start+=token.size();
        size_t end=data.find('&',start);
        string value=(end==string::npos)?data.substr(start):data.substr(start,end-start);
        return decode(value);
    }

    string patientJson(Patient *p) {
        stringstream s;
        s<<"{\"id\":"<<p->id<<",\"name\":\""<<jsonEscape(p->name)
         <<"\",\"phone\":\""<<jsonEscape(p->phone)<<"\",\"age\":\""
         <<jsonEscape(p->age)<<"\"}";
        return s.str();
    }

    string doctorJson(Doctor *d) {
        stringstream s;
        s<<"{\"id\":"<<d->id<<",\"name\":\""<<jsonEscape(d->name)
         <<"\",\"specialization\":\""<<jsonEscape(d->specialization)
         <<"\",\"fee\":"<<d->fee<<"}";
        return s.str();
    }

    string appointmentJson(Appointment *a) {
        stringstream s;
        s<<"{\"id\":"<<a->id<<",\"patientId\":"<<a->patientId
         <<",\"doctorId\":"<<a->doctorId<<",\"patientName\":\""
         <<jsonEscape(a->patientName)<<"\",\"doctorName\":\""
         <<jsonEscape(a->doctorName)<<"\",\"date\":\""<<jsonEscape(a->date)
         <<"\",\"status\":\""<<jsonEscape(a->status)<<"\"}";
        return s.str();
    }

    string makeArray(vector<string> items) {
        string result="[";
        for(size_t i=0;i<items.size();i++) {
            if(i) result+=",";
            result+=items[i];
        }
        return result+"]";
    }

    void enqueue(int id) {
        QueueNode *node=new QueueNode(id);
        if(rearNode==NULL) frontNode=rearNode=node;
        else { rearNode->next=node; rearNode=node; }
    }

    int dequeue() {
        if(frontNode==NULL) return -1;
        QueueNode *temp=frontNode;
        int id=temp->appointmentId;
        frontNode=frontNode->next;
        if(frontNode==NULL) rearNode=NULL;
        delete temp;
        return id;
    }

    void pushHistory(string value) {
        StackNode *node=new StackNode(value);
        node->next=topNode;
        topNode=node;
    }

public:
    HospitalSystem() {
        patientHead=NULL; appointmentHead=appointmentTail=NULL;
        doctorRoot=NULL; frontNode=rearNode=NULL; topNode=NULL;
        nextPatient=1; nextDoctor=1; nextAppointment=1;
        addDoctor("Dr. Ahmed","General Physician",1500);
        addDoctor("Dr. Sara","Cardiologist",2500);
        addDoctor("Dr. Usman","Dermatologist",2000);
    }

    void addPatient(string name,string phone,string age) {
        Patient *node=new Patient(nextPatient++,name,phone,age);
        if(patientHead==NULL) patientHead=node;
        else {
            Patient *temp=patientHead;
            while(temp->next) temp=temp->next;
            temp->next=node;
        }
    }

    bool deletePatient(int id) {
        Patient *temp=patientHead,*previous=NULL;
        while(temp && temp->id!=id) { previous=temp; temp=temp->next; }
        if(temp==NULL) return false;
        if(previous==NULL) patientHead=temp->next;
        else previous->next=temp->next;
        delete temp; return true;
    }

    Patient* searchPatient(int id) {
        Patient *temp=patientHead;
        while(temp) { if(temp->id==id) return temp; temp=temp->next; }
        return NULL;
    }

    void addDoctor(string name,string specialization,double fee) {
        Doctor *node=new Doctor(nextDoctor++,name,specialization,fee);
        doctorRoot=insertDoctorNode(doctorRoot,node);
    }

    bool deleteDoctor(int id) {
        if(findDoctorNode(doctorRoot,id)==NULL) return false;
        doctorRoot=deleteDoctorNode(doctorRoot,id); return true;
    }

    Doctor* searchDoctor(int id) {
        return findDoctorNode(doctorRoot,id);
    }

    vector<Doctor*> getDoctors() {
        vector<Doctor*> items;
        doctorsInOrder(doctorRoot,items);
        return items;
    }

    bool bookAppointment(int patientId,int doctorId,string date) {
        Patient *p=searchPatient(patientId);
        Doctor *d=searchDoctor(doctorId);
        if(p==NULL || d==NULL) return false;
        Appointment *node=new Appointment(nextAppointment++,patientId,doctorId,p->name,d->name,date);
        if(appointmentHead==NULL) appointmentHead=appointmentTail=node;
        else {
            appointmentTail->next=node;
            node->prev=appointmentTail;
            appointmentTail=node;
        }
        enqueue(node->id);
        return true;
    }

    bool cancelAppointment(int id) {
        Appointment *temp=appointmentHead;
        while(temp && temp->id!=id) temp=temp->next;
        if(temp==NULL || temp->status=="Cancelled") return false;
        temp->status="Cancelled";
        stringstream s;
        s<<"Appointment #"<<temp->id<<" cancelled for "<<temp->patientName;
        pushHistory(s.str());
        return true;
    }

    bool updateStatus(int id,string status) {
        Appointment *temp=appointmentHead;
        while(temp && temp->id!=id) temp=temp->next;
        if(temp==NULL) return false;
        temp->status=status;
        return true;
    }

    vector<string> patientsList() {
        vector<string> result;
        Patient *temp=patientHead;
        while(temp) { result.push_back(patientJson(temp)); temp=temp->next; }
        return result;
    }

    vector<string> doctorsList(bool byFee=false) {
        vector<Doctor*> items=getDoctors();
        if(byFee) {
            for(size_t i=0;i<items.size();i++)
                for(size_t j=0;j+1<items.size()-i;j++)
                    if(items[j]->fee>items[j+1]->fee) swap(items[j],items[j+1]);
        }
        vector<string> result;
        for(size_t i=0;i<items.size();i++) result.push_back(doctorJson(items[i]));
        return result;
    }

    vector<string> appointmentsList() {
        vector<Appointment*> items;
        Appointment *temp=appointmentHead;
        while(temp) { items.push_back(temp); temp=temp->next; }
        for(size_t i=0;i<items.size();i++) {
            size_t minIndex=i;
            for(size_t j=i+1;j<items.size();j++)
                if(items[j]->id<items[minIndex]->id) minIndex=j;
            swap(items[i],items[minIndex]);
        }
        vector<string> result;
        for(size_t i=0;i<items.size();i++) result.push_back(appointmentJson(items[i]));
        return result;
    }

    vector<string> historyList() {
        vector<string> result;
        StackNode *temp=topNode;
        while(temp) {
            result.push_back("\""+jsonEscape(temp->record)+"\"");
            temp=temp->next;
        }
        return result;
    }

    string dashboard() {
        int pc=0,dc=0,ac=0,pending=0,completed=0;
        Patient *p=patientHead; while(p) { pc++; p=p->next; }
        vector<Doctor*> ds=getDoctors(); dc=(int)ds.size();
        Appointment *a=appointmentHead;
        while(a) {
            ac++;
            if(a->status=="Pending") pending++;
            if(a->status=="Completed") completed++;
            a=a->next;
        }
        stringstream s;
        s<<"{\"patients\":"<<pc<<",\"doctors\":"<<dc<<",\"appointments\":"<<ac
         <<",\"pending\":"<<pending<<",\"completed\":"<<completed<<"}";
        return s.str();
    }

    string handle(string method,string path,string body) {
        if(path=="/api/dashboard") return dashboard();
        if(path=="/api/patients" && method=="GET") return makeArray(patientsList());
        if(path=="/api/doctors" && method=="GET") return makeArray(doctorsList(false));
        if(path=="/api/doctors/sort" && method=="GET") return makeArray(doctorsList(true));
        if(path=="/api/appointments" && method=="GET") return makeArray(appointmentsList());
        if(path=="/api/history") return makeArray(historyList());

        if(path=="/api/patients/add" && method=="POST") {
            string name=getValue(body,"name"),phone=getValue(body,"phone"),age=getValue(body,"age");
            if(name.empty() || phone.empty() || age.empty()) return "{\"ok\":false,\"message\":\"Please fill all patient fields.\"}";
            addPatient(name,phone,age); return "{\"ok\":true,\"message\":\"Patient added successfully.\"}";
        }
        if(path=="/api/patients/delete" && method=="POST") {
            bool ok=deletePatient(atoi(getValue(body,"id").c_str()));
            return ok?"{\"ok\":true,\"message\":\"Patient deleted.\"}":"{\"ok\":false,\"message\":\"Patient ID not found.\"}";
        }
        if(path=="/api/patients/search" && method=="GET") {
            string query=path; (void)query;
            return makeArray(patientsList());
        }
        if(path=="/api/doctors/add" && method=="POST") {
            string name=getValue(body,"name"),spec=getValue(body,"specialization");
            double fee=atof(getValue(body,"fee").c_str());
            if(name.empty() || spec.empty() || fee<=0) return "{\"ok\":false,\"message\":\"Enter valid doctor details.\"}";
            addDoctor(name,spec,fee); return "{\"ok\":true,\"message\":\"Doctor added successfully.\"}";
        }
        if(path=="/api/doctors/delete" && method=="POST") {
            bool ok=deleteDoctor(atoi(getValue(body,"id").c_str()));
            return ok?"{\"ok\":true,\"message\":\"Doctor deleted.\"}":"{\"ok\":false,\"message\":\"Doctor ID not found.\"}";
        }
        if(path=="/api/doctors/search" && method=="GET") {
            vector<Doctor*> items=getDoctors();
            int id=atoi(getValue(path,"id").c_str());
            int low=0,high=(int)items.size()-1; Doctor *found=NULL;
            while(low<=high) {
                int mid=(low+high)/2;
                if(items[mid]->id==id) { found=items[mid]; break; }
                if(items[mid]->id<id) low=mid+1; else high=mid-1;
            }
            if(found) return "["+doctorJson(found)+"]";
            return "[]";
        }
        if(path=="/api/appointments/book" && method=="POST") {
            bool ok=bookAppointment(atoi(getValue(body,"patientId").c_str()),
                atoi(getValue(body,"doctorId").c_str()),getValue(body,"date"));
            return ok?"{\"ok\":true,\"message\":\"Appointment booked and added to waiting queue.\"}":"{\"ok\":false,\"message\":\"Patient or doctor ID is invalid.\"}";
        }
        if(path=="/api/appointments/cancel" && method=="POST") {
            bool ok=cancelAppointment(atoi(getValue(body,"id").c_str()));
            return ok?"{\"ok\":true,\"message\":\"Appointment cancelled.\"}":"{\"ok\":false,\"message\":\"Appointment not found or already cancelled.\"}";
        }
        if(path=="/api/appointments/status" && method=="POST") {
            bool ok=updateStatus(atoi(getValue(body,"id").c_str()),getValue(body,"status"));
            return ok?"{\"ok\":true,\"message\":\"Appointment status updated.\"}":"{\"ok\":false,\"message\":\"Appointment ID not found.\"}";
        }
        return "{\"ok\":false,\"message\":\"API route not found.\"}";
    }
};

string readFile(string fileName) {
    FILE *file=fopen(fileName.c_str(),"rb");
    if(!file) return "";
    fseek(file,0,SEEK_END); long size=ftell(file); rewind(file);
    string data(size,' ');
    fread(&data[0],1,size,file); fclose(file);
    return data;
}

string httpResponse(string body,string type="application/json") {
    stringstream response;
    response<<"HTTP/1.1 200 OK\r\n";
    response<<"Content-Type: "<<type<<"; charset=utf-8\r\n";
    response<<"Access-Control-Allow-Origin: *\r\n";
    response<<"Access-Control-Allow-Methods: GET, POST, OPTIONS\r\n";
    response<<"Access-Control-Allow-Headers: Content-Type\r\n";
    response<<"Content-Length: "<<body.size()<<"\r\n";
    response<<"Connection: close\r\n\r\n"<<body;
    return response.str();
}

int main() {
    WSADATA wsa;
    if(WSAStartup(MAKEWORD(2,2),&wsa)!=0) {
        cout<<"Winsock could not start."<<endl; return 1;
    }
    SOCKET serverSocket=socket(AF_INET,SOCK_STREAM,0);
    if(serverSocket==INVALID_SOCKET) {
        cout<<"Could not create server socket."<<endl;
        WSACleanup(); return 1;
    }
    sockaddr_in serverAddress;
    serverAddress.sin_family=AF_INET;
    serverAddress.sin_port=htons(8080);
    serverAddress.sin_addr.s_addr=inet_addr("127.0.0.1");
    if(bind(serverSocket,(sockaddr*)&serverAddress,sizeof(serverAddress))==SOCKET_ERROR) {
        cout<<"Port 8080 is busy. Close the other server and try again."<<endl;
        closesocket(serverSocket); WSACleanup(); return 1;
    }
    listen(serverSocket,5);
    HospitalSystem hospital;
    cout<<"Hospital Appointment System is running."<<endl;
    cout<<"Open frontend/index.html in your browser."<<endl;
    cout<<"Keep this console window open while using the system."<<endl;

    while(true) {
        SOCKET client=accept(serverSocket,NULL,NULL);
        if(client==INVALID_SOCKET) continue;
        char buffer[16384];
        int received=recv(client,buffer,sizeof(buffer)-1,0);
        if(received<=0) { closesocket(client); continue; }
        buffer[received]='\0';
        string request(buffer);
        string method="GET",path="/",body="";
        size_t firstSpace=request.find(' ');
        size_t secondSpace=request.find(' ',firstSpace+1);
        if(firstSpace!=string::npos && secondSpace!=string::npos) {
            method=request.substr(0,firstSpace);
            path=request.substr(firstSpace+1,secondSpace-firstSpace-1);
        }
        size_t bodyStart=request.find("\r\n\r\n");
        if(bodyStart!=string::npos) body=request.substr(bodyStart+4);
        size_t question=path.find('?');
        string query="";
        if(question!=string::npos) { query=path.substr(question+1); path=path.substr(0,question); }
        string responseBody;
        string contentType="application/json";
        if(method=="OPTIONS") responseBody="";
        else if(path=="/" || path=="/index.html") {
            responseBody=readFile("frontend/index.html"); contentType="text/html";
        } else if(path=="/style.css") {
            responseBody=readFile("frontend/style.css"); contentType="text/css";
        } else if(path=="/app.js") {
            responseBody=readFile("frontend/app.js"); contentType="application/javascript";
        } else {
            responseBody=hospital.handle(method,path,body);
            if(path=="/api/doctors/search") {
                // The query string is appended so the backend can use binary search.
                responseBody=hospital.handle(method,path,query);
            }
        }
        string response=httpResponse(responseBody,contentType);
        send(client,response.c_str(),(int)response.size(),0);
        closesocket(client);
    }
    closesocket(serverSocket);
    WSACleanup();
    return 0;
}
