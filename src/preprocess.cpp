#include "graph.hpp"

void generate_subgraph_query(int i, string outputpath) {
    vector<int> csr_vlist;
    vector<node> csr_elist;
    switch (i)
    {
    case 0:
        csr_vlist = {0,2,4,6};
        csr_elist = {1,2,0,2,0,1};
        break;
    case 1:
        csr_vlist = {0,2,4,6,8};
        csr_elist = {1,3,0,2,1,3,0,2};
        break;
    case 2:
        csr_vlist = {0,3,5,8,10};
        csr_elist = {1,2,3,0,2,0,1,3,0,2};
        break;    
    case 3:
        csr_vlist = {0,3,6,8,10,12};
        csr_elist = {2,3,4,2,3,4,0,1,0,1,0,1};
        break;  
    case 4:
        csr_vlist = {0,4,8,10,12,14,16};
        csr_elist = {2,3,4,5,2,3,4,5,0,1,0,1,0,1,0,1};
        break;  
    case 5:
        csr_vlist = {0,4,8,12,16,20};
        csr_elist = {1,2,3,4,0,2,3,4,0,1,3,4,0,1,2,4,0,1,2,3};
        break;  
    case 6:
        csr_vlist = {0,5,10,15,20,25,30};
        csr_elist = {1,2,3,4,5,0,2,3,4,5,0,1,3,4,5,0,1,2,4,5,0,1,2,3,5,0,1,2,3,4};
        break;  
    default:
        break;
    }

    ofstream csr_vlist_binfile(outputpath + "/q" + to_string(i) + "_csr_vlist.bin", ios::binary);
    csr_vlist_binfile.write(reinterpret_cast<char*>(csr_vlist.data()), csr_vlist.size() * sizeof(int));
    csr_vlist_binfile.close();

    ofstream csr_elist_binfile(outputpath + "/q" + to_string(i) + "_csr_elist.bin", ios::binary);
    csr_elist_binfile.write(reinterpret_cast<char*>(csr_elist.data()), csr_elist.size() * sizeof(node));
    csr_elist_binfile.close();
}

int main(int argc, char** argv) {
    string graphdir = argv[1];
    string graphfile = argv[2];
    int vertex_rehash = stoi(argv[3]);

    Graph g(graphdir + graphfile, vertex_rehash);
    g.save_as_binfile(graphdir + "/origin/csr_vlist.bin", graphdir + "/origin/csr_elist.bin");
    return 0;
}

// int main(int argc, char** argv) {
//     int query_id = stoi(argv[1]);
//     string outputpath = argv[2];
//     generate_subgraph_query(query_id, outputpath);  
// }