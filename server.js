const express = require('express');
const fs = require('fs');
const multer = require('multer');

const app = express();
app.use(express.json());
app.use(express.static('public'));

const upload = multer({ dest: 'uploads/' });

// load users
let users = {};
if(fs.existsSync('users.json')){
  users = JSON.parse(fs.readFileSync('users.json'));
}

// SAVE USERS
function saveUsers(){
  fs.writeFileSync('users.json', JSON.stringify(users,null,2));
}

// REGISTER
app.post('/api/register',(req,res)=>{
  let {user,pass} = req.body;

  if(users[user]){
    return res.json({ok:false});
  }

  users[user] = {
    pass,
    role: user === "admin" ? "admin" : "user"
  };

  saveUsers();
  res.json({ok:true});
});

// LOGIN
app.post('/api/login',(req,res)=>{
  let {user,pass} = req.body;

  if(!users[user] || users[user].pass !== pass){
    return res.json({ok:false});
  }

  res.json({
    ok:true,
    role: users[user].role
  });
});

// UPLOAD FILE
app.post('/api/upload', upload.single('file'), (req,res)=>{
  res.json({ok:true});
});

// LIST FILE
app.get('/api/files',(req,res)=>{
  let files = fs.readdirSync('uploads');
  res.json(files);
});

app.listen(8080, ()=>{
  console.log("Server chạy tại http://localhost:8080");
});